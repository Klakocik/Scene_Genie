// Copyright Epic Games, Inc. All Rights Reserved.

#include "SSceneGeniePanel.h"
#include "SceneGenieData.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Styling/AppStyle.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "Engine/StaticMesh.h"
#include "Widgets/Views/STableViewBase.h"
#include "Widgets/Views/STableRow.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

void SSceneGeniePanel::Construct(const FArguments& InArgs)
{
	// Initialize LLM Service
	ULLMService::Initialize();
	
	// Populate data models with LLM options from service
	const TArray<FLLMModelConfig>& AvailableModels = ULLMService::GetAvailableModels();
	for (const FLLMModelConfig& Model : AvailableModels)
	{
		LLMOptions.Add(MakeShareable(new FString(Model.DisplayName)));
	}
	
	if (LLMOptions.Num() > 0)
	{
		SelectedLLM = LLMOptions[0];
	}
	
	ChatHistory.Add(MakeShareable(new FString(TEXT("Chat from 2024-05-21"))));
	ChatHistory.Add(MakeShareable(new FString(TEXT("Old scene generation"))));
	ChatHistory.Add(MakeShareable(new FString(TEXT("Test conversation"))));

	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Horizontal)

		// Main content area
		+ SSplitter::Slot()
		.Value(0.8f)
		[
			SNew(SSplitter)
			.Orientation(Orient_Vertical)

			// Yellow: Conversation ScrollBox
			+ SSplitter::Slot()
			.Value(0.7f)
			[
				SNew(SBorder)
				.Padding(FMargin(3))
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				[
					SAssignNew(ConversationScrollBox, SScrollBox)
				]
			]

			// Green & Pink: Input area
			+ SSplitter::Slot()
			.Value(0.3f)
			[
				SNew(SVerticalBox)

				// Green: Prompt and Asset List
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SNew(SBorder)
					.BorderImage(this, &SSceneGeniePanel::GetDropZoneBorderBrush)
					.Padding(2)
					[
						SNew(SSplitter)
						.Orientation(Orient_Vertical)
						+ SSplitter::Slot()
						.Value(0.6f)
						[
							SAssignNew(PromptInputBox, SMultiLineEditableTextBox)
							.HintText(LOCTEXT("PromptHint", "Enter your prompt here, or drag assets..."))
							.OnTextChanged(this, &SSceneGeniePanel::OnPromptTextChanged)
						]
						+ SSplitter::Slot()
						.Value(0.4f)
						[
							SAssignNew(AssetListView, SListView<TSharedPtr<FSceneGenieAssetData>>)
							.ListItemsSource(&DroppedAssets)
							.OnGenerateRow(this, &SSceneGeniePanel::OnGenerateRowForAssetList)
							.HeaderRow
							(
								SNew(SHeaderRow)
								+ SHeaderRow::Column("AssetName").DefaultLabel(LOCTEXT("AssetNameHeader", "Asset Name")).FillWidth(0.5f)
								+ SHeaderRow::Column("AssetType").DefaultLabel(LOCTEXT("AssetTypeHeader", "Type")).FillWidth(0.25f)
								+ SHeaderRow::Column("AssetClass").DefaultLabel(LOCTEXT("AssetClassHeader", "Class")).FillWidth(0.25f)
							)
						]
					]
				]

				// Pink: LLM Selector and Send button
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0, 5, 0, 0)
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						SAssignNew(LLMSelector, SComboBox<TSharedPtr<FString>>)
						.OptionsSource(&LLMOptions)
						.OnGenerateWidget(this, &SSceneGeniePanel::OnGenerateWidgetForLLMSelector)
						.OnSelectionChanged(this, &SSceneGeniePanel::OnLLMSelectionChanged)
						.InitiallySelectedItem(SelectedLLM)
						[
							SNew(STextBlock)
							.Text(this, &SSceneGeniePanel::GetSelectedLLMText)
						]
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(5, 0, 5, 0)
					[
						SNew(SButton)
						.OnClicked(this, &SSceneGeniePanel::ClearAssets)
						.Text(LOCTEXT("ClearAssetsButton", "Clear Assets"))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(5, 0, 5, 0)
					[
						SNew(SButton)
						.OnClicked(this, &SSceneGeniePanel::OnSettingsClicked)
						.Text(LOCTEXT("SettingsButton", "Settings"))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0, 0, 0, 0)
					[
						SNew(SButton)
						.OnClicked(this, &SSceneGeniePanel::OnSendClicked)
						.Text(LOCTEXT("GenerateButton", "Generate Scene"))
					]
				]
			]
		]
		
		// Purple: History panel
		+ SSplitter::Slot()
		.Value(0.2f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(2)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("HistoryHeader", "Chat History"))
				.Font(FAppStyle::GetFontStyle("BoldFont"))
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SBorder)
				.Padding(FMargin(3))
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				[
					SAssignNew(HistoryListView, SListView<TSharedPtr<FString>>)
					.ListItemsSource(&ChatHistory)
					.OnGenerateRow(this, &SSceneGeniePanel::OnGenerateRowForHistoryList)
				]
			]
		]
	];
}

void SSceneGeniePanel::OnDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	if (DragDropEvent.GetOperationAs<FAssetDragDropOp>())
	{
		bIsDragOver = true;
	}
}

void SSceneGeniePanel::OnDragLeave(const FDragDropEvent& DragDropEvent)
{
	bIsDragOver = false;
}

FReply SSceneGeniePanel::OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	bIsDragOver = false;
	
	TSharedPtr<FAssetDragDropOp> AssetDragDropOp = DragDropEvent.GetOperationAs<FAssetDragDropOp>();
	if (AssetDragDropOp)
	{
		for (const FAssetData& Asset : AssetDragDropOp->GetAssets())
		{
			// Process the asset using the asset processor
			TSharedPtr<FSceneGenieAssetData> ProcessedAssetData = USceneGenieAssetProcessor::ProcessAsset(Asset);
			
			if (ProcessedAssetData.IsValid())
			{
				DroppedAssets.Add(ProcessedAssetData);
				FString AssetTypeString = UEnum::GetValueAsString(ProcessedAssetData->AssetType);
				UE_LOG(LogTemp, Log, TEXT("Processed asset: %s, Type: %s"), 
					*ProcessedAssetData->AssetName, 
					*AssetTypeString);
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Failed to process asset: %s"), *Asset.GetObjectPathString());
			}
		}

		AssetListView->RequestListRefresh();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

const FSlateBrush* SSceneGeniePanel::GetDropZoneBorderBrush() const
{
	if (bIsDragOver)
	{
		return FAppStyle::GetBrush("Graph.Panel.SolidHighlight_Valid");
	}
	return FAppStyle::GetBrush("ToolPanel.GroupBorder");
}

TSharedRef<ITableRow> SSceneGeniePanel::OnGenerateRowForAssetList(TSharedPtr<FSceneGenieAssetData> InItem, const TSharedRef<STableViewBase>& OwnerTable)
{
	// Get asset type as string
	FString AssetTypeStr = TEXT("Unknown");
	UEnum* AssetTypeEnum = StaticEnum<ESceneGenieAssetType>();
	if (AssetTypeEnum && InItem.IsValid())
	{
		AssetTypeStr = AssetTypeEnum->GetNameStringByValue(static_cast<int64>(InItem->AssetType));
		AssetTypeStr.RemoveFromStart(TEXT("ESceneGenieAssetType::"));
	}

	return SNew(STableRow<TSharedPtr<FSceneGenieAssetData>>, OwnerTable)
		.Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(0.5f)
			.Padding(0, 0, 5, 0)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(InItem->AssetName))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.25f)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(AssetTypeStr))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.25f)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(InItem->AssetClass ? FText::FromString(InItem->AssetClass->GetName()) : LOCTEXT("InvalidClass", "Invalid Class"))
			]
		];
}

TSharedRef<ITableRow> SSceneGeniePanel::OnGenerateRowForHistoryList(TSharedPtr<FString> InItem, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FString>>, OwnerTable)
		.Padding(3.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(*InItem))
		];
}

TSharedRef<SWidget> SSceneGeniePanel::OnGenerateWidgetForLLMSelector(TSharedPtr<FString> InItem)
{
	return SNew(STextBlock).Text(FText::FromString(*InItem));
}

void SSceneGeniePanel::OnLLMSelectionChanged(TSharedPtr<FString> NewSelection, ESelectInfo::Type SelectInfo)
{
	SelectedLLM = NewSelection;
	
	// Log selection
	if (SelectedLLM.IsValid())
	{
		UE_LOG(LogTemp, Log, TEXT("Selected LLM: %s"), **SelectedLLM);
	}
}

FReply SSceneGeniePanel::OnSendClicked()
{
	// Check if we have a prompt 
	if (UserPrompt.IsEmpty())
	{
		// Add a notification or message that a prompt is required
		UE_LOG(LogTemp, Warning, TEXT("No prompt provided for Scene Genie"));
		return FReply::Handled();
	}

	// Find the selected model config
	const TArray<FLLMModelConfig>& AvailableModels = ULLMService::GetAvailableModels();
	FLLMModelConfig ModelConfig;
	bool bFoundModel = false;
	
	if (SelectedLLM.IsValid())
	{
		FString SelectedModelName = *SelectedLLM;
		for (const FLLMModelConfig& Config : AvailableModels)
		{
			if (Config.DisplayName == SelectedModelName)
			{
				ModelConfig = Config;
				bFoundModel = true;
				break;
			}
		}
	}
	
	if (!bFoundModel)
	{
		UE_LOG(LogTemp, Warning, TEXT("Selected LLM model not found, using default"));
		if (AvailableModels.Num() > 0)
		{
			ModelConfig = AvailableModels[0];
		}
		else
		{
			// Fallback to local API if no models available
			UE_LOG(LogTemp, Error, TEXT("No LLM models available, falling back to local API"));
			return UseLocalApi();
		}
	}
	
	// Check if API key is available
	FString ApiKey = ULLMService::GetApiKey(ModelConfig.Provider);
	if (ApiKey.IsEmpty())
	{
		// Show error message about missing API key
		TSharedPtr<SVerticalBox> ErrorWidget = SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(5)
			[
				SNew(SBorder)
				.Padding(10)
				.BorderImage(FAppStyle::GetBrush("Notification.Background"))
				.BorderBackgroundColor(FLinearColor(0.5f, 0.0f, 0.0f, 0.7f))
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("MissingApiKey", "Missing API key for {0}. Please set the environment variable."), 
						FText::FromString(GetProviderName(ModelConfig.Provider))))
					.ColorAndOpacity(FLinearColor::White)
				]
			];
		
		ConversationScrollBox->AddSlot()
		[
			ErrorWidget.ToSharedRef()
		];
		
		// Auto scroll
		ConversationScrollBox->ScrollToEnd();
		
		UE_LOG(LogTemp, Error, TEXT("Missing API key for %s provider"), *GetProviderName(ModelConfig.Provider));
		return FReply::Handled();
	}

	// Update the conversation to show what is being sent
	TSharedPtr<SVerticalBox> MessageWidget = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(5)
		[
			SNew(SBorder)
			.Padding(10)
			.BorderImage(FAppStyle::GetBrush("ChatMessage.Self"))
			.BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.1f, 0.7f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(UserPrompt))
				.ColorAndOpacity(FLinearColor::White)
			]
		];
	
	ConversationScrollBox->AddSlot()
	[
		MessageWidget.ToSharedRef()
	];
	
	// Create system indicator that shows which LLM is being used
	TSharedPtr<SVerticalBox> SystemWidget = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(5)
		[
			SNew(SBorder)
			.Padding(5)
			.BorderImage(FAppStyle::GetBrush("Notification.Border"))
			.BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.2f, 0.7f))
			[
				SNew(STextBlock)
				.Text(FText::Format(LOCTEXT("ProcessingWith", "Processing with {0}..."), FText::FromString(ModelConfig.DisplayName)))
				.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 1.0f))
				.Font(FAppStyle::GetFontStyle("SmallFont"))
			]
		];
	
	ConversationScrollBox->AddSlot()
	[
		SystemWidget.ToSharedRef()
	];
	
	// Auto scroll
	ConversationScrollBox->ScrollToEnd();
	
	// Create HTTP request using the LLMService
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = ULLMService::CreateApiRequest(
		ModelConfig,
		UserPrompt,
		DroppedAssets
	);

	// Set up response handlers
	HttpRequest->OnProcessRequestComplete().BindLambda([this, ModelConfig](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid())
		{
			// Get the response body
			const FString ResponseBody = Response->GetContentAsString();
			
			// Log the response
			UE_LOG(LogTemp, Log, TEXT("LLM API response: %s"), *ResponseBody);
			
			// Parse the response using the LLMService
			TArray<FSceneGenieAction> Actions = ULLMService::ParseApiResponse(ModelConfig, ResponseBody);
			
			// Log the actions
			UE_LOG(LogTemp, Log, TEXT("Parsed %d actions from LLM response"), Actions.Num());
			for (const FSceneGenieAction& Action : Actions)
			{
				UE_LOG(LogTemp, Log, TEXT("Action: %s"), *Action.ActionName);
				for (const auto& Param : Action.Parameters)
				{
					UE_LOG(LogTemp, Log, TEXT("  - %s: %s"), *Param.Key, *Param.Value);
				}
			}
			
			// Show the response in the conversation
			TSharedPtr<SVerticalBox> ResponseWidget = SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(5)
				[
					SNew(SBorder)
					.Padding(10)
					.BorderImage(FAppStyle::GetBrush("ChatMessage.Other"))
					.BorderBackgroundColor(FLinearColor(0.0f, 0.12f, 0.2f, 0.7f))
					[
						SNew(STextBlock)
						.Text(FText::Format(LOCTEXT("SceneGenieResponse", "Received {0} actions from {1}"), 
							FText::AsNumber(Actions.Num()),
							FText::FromString(ModelConfig.DisplayName)))
						.ColorAndOpacity(FLinearColor::White)
					]
				];
			
			ConversationScrollBox->AddSlot()
			[
				ResponseWidget.ToSharedRef()
			];
			
			// Auto scroll to bottom
			ConversationScrollBox->ScrollToEnd();
		}
		else
		{
			// Log error
			UE_LOG(LogTemp, Error, TEXT("LLM HTTP request failed"));
			if (Response.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("HTTP Response code: %d, Error: %s"), 
					Response->GetResponseCode(), 
					*Response->GetContentAsString());
			}
			
			// Show error in conversation
			TSharedPtr<SVerticalBox> ErrorWidget = SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(5)
				[
					SNew(SBorder)
					.Padding(10)
					.BorderImage(FAppStyle::GetBrush("Notification.Background"))
					.BorderBackgroundColor(FLinearColor(0.5f, 0.0f, 0.0f, 0.7f))
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Failed to connect to API. Using local server as fallback.")))
						.ColorAndOpacity(FLinearColor::White)
					]
				];
			
			ConversationScrollBox->AddSlot()
			[
				ErrorWidget.ToSharedRef()
			];
			
			// Auto scroll to bottom
			ConversationScrollBox->ScrollToEnd();
			
			// Try local API as fallback
			UseLocalApi();
		}
	});

	// Send the request
	HttpRequest->ProcessRequest();
	
	// Reset the input field
	PromptInputBox->SetText(FText::GetEmpty());
	UserPrompt.Empty();
	
	return FReply::Handled();
}

FReply SSceneGeniePanel::UseLocalApi()
{
	// Check if we have a prompt - guard against empty prompt when called from a failed API request
	if (UserPrompt.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("No prompt provided for Scene Genie local API"));
		return FReply::Handled();
	}

	// Create request payload
	FSceneGenieRequestPayload RequestPayload;
	RequestPayload.UserPrompt = UserPrompt;
	
	// Set available actions (can be expanded)
	RequestPayload.AvailableActions = {
		TEXT("place_asset"),
		TEXT("rotate_asset"),
		TEXT("set_scale"),
		TEXT("group_assets"),
		TEXT("add_lighting"),
		TEXT("apply_material")
	};
	
	// Add processed assets to the payload
	RequestPayload.ProcessedAssets = DroppedAssets;
	
	// Convert to JSON
	FString JsonPayload = RequestPayload.ToJson();
	
	// Log the full JSON payload
	UE_LOG(LogTemp, Log, TEXT("Scene Genie local API payload: %s"), *JsonPayload);
	
	// Create an HTTP request
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetVerb("POST");
	HttpRequest->SetURL("http://127.0.0.1:5000/generate");
	HttpRequest->SetHeader("Content-Type", "application/json");
	HttpRequest->SetContentAsString(JsonPayload);

	// Set up response handlers
	HttpRequest->OnProcessRequestComplete().BindLambda([this](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid())
		{
			// Get the response body
			const FString ResponseBody = Response->GetContentAsString();
			
			// Log the response
			UE_LOG(LogTemp, Log, TEXT("Scene Genie server response: %s"), *ResponseBody);
			
			// Parse the JSON response
			TArray<FSceneGenieAction> Actions;
			TSharedPtr<FJsonValue> JsonValue;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseBody);
			
			if (FJsonSerializer::Deserialize(JsonReader, JsonValue) && JsonValue.IsValid())
			{
				TArray<TSharedPtr<FJsonValue>> JsonArray = JsonValue->AsArray();
				for (const TSharedPtr<FJsonValue>& ActionValue : JsonArray)
				{
					TSharedPtr<FJsonObject> ActionObject = ActionValue->AsObject();
					if (ActionObject.IsValid())
					{
						FString ActionName;
						if (ActionObject->TryGetStringField("ActionName", ActionName))
						{
							FSceneGenieAction Action(ActionName);
							
							const TSharedPtr<FJsonObject>* ParametersObject;
							if (ActionObject->TryGetObjectField("Parameters", ParametersObject))
							{
								for (const auto& Pair : (*ParametersObject)->Values)
								{
									Action.Parameters.Add(Pair.Key, Pair.Value->AsString());
								}
							}
							
							Actions.Add(Action);
							
							// Log the parsed action for debugging
							UE_LOG(LogTemp, Log, TEXT("Parsed Action: %s"), *ActionName);
							for (const auto& Param : Action.Parameters)
							{
								UE_LOG(LogTemp, Log, TEXT("  - %s: %s"), *Param.Key, *Param.Value);
							}
						}
					}
				}
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("Failed to parse Scene Genie response as JSON"));
			}
			
			// Show the response in the conversation (in a different format than user messages)
			TSharedPtr<SVerticalBox> ResponseWidget = SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(5)
				[
					SNew(SBorder)
					.Padding(10)
					.BorderImage(FAppStyle::GetBrush("ChatMessage.Other"))
					.BorderBackgroundColor(FLinearColor(0.0f, 0.12f, 0.2f, 0.7f))
					[
						SNew(STextBlock)
						.Text(FText::Format(LOCTEXT("SceneGenieLocalResponse", "Received {0} actions from local server"), FText::AsNumber(Actions.Num())))
						.ColorAndOpacity(FLinearColor::White)
					]
				];
			
			ConversationScrollBox->AddSlot()
			[
				ResponseWidget.ToSharedRef()
			];
			
			// Auto scroll to bottom
			ConversationScrollBox->ScrollToEnd();
		}
		else
		{
			// Log error
			UE_LOG(LogTemp, Error, TEXT("Scene Genie HTTP request failed"));
			if (Response.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("HTTP Response code: %d, Error: %s"), 
					Response->GetResponseCode(), 
					*Response->GetContentAsString());
			}
			
			// Show error in conversation
			TSharedPtr<SVerticalBox> ErrorWidget = SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(5)
				[
					SNew(SBorder)
					.Padding(10)
					.BorderImage(FAppStyle::GetBrush("Notification.Background"))
					.BorderBackgroundColor(FLinearColor(0.5f, 0.0f, 0.0f, 0.7f))
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("Failed to connect to server. Please check server status and try again.")))
						.ColorAndOpacity(FLinearColor::White)
					]
				];
			
			ConversationScrollBox->AddSlot()
			[
				ErrorWidget.ToSharedRef()
			];
			
			// Auto scroll to bottom
			ConversationScrollBox->ScrollToEnd();
		}
	});

	// Send the request
	HttpRequest->ProcessRequest();
	
	return FReply::Handled();
}

void SSceneGeniePanel::OnPromptTextChanged(const FText& InText)
{
	UserPrompt = InText.ToString();
}

FReply SSceneGeniePanel::ClearAssets()
{
	DroppedAssets.Empty();
	AssetListView->RequestListRefresh();
	return FReply::Handled();
}

FReply SSceneGeniePanel::OnSettingsClicked()
{
	// Create the settings window first
	TSharedPtr<SWindow> SettingsWindow = SNew(SWindow)
		.Title(LOCTEXT("SettingsWindowTitle", "Scene Genie Settings"))
		.SizingRule(ESizingRule::Autosized)
		.ClientSize(FVector2D(600, 400))
		.SupportsMaximize(false)
		.SupportsMinimize(false);
	
	// Create the settings window content
	TSharedPtr<SBorder> SettingsContent = SNew(SBorder)
		.Padding(20)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 20)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("ApiKeysHeader", "API Key Status"))
				.Font(FAppStyle::GetFontStyle("LargeFont"))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 10)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				.Padding(10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(0.4f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("AnthropicApiKeyLabel", "Anthropic API Key:"))
						.Font(FAppStyle::GetFontStyle("BoldFont"))
					]
					+ SHorizontalBox::Slot()
					.FillWidth(0.6f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(ULLMService::GetApiKey(ELLMProvider::Anthropic).IsEmpty() ? 
							TEXT("❌ Not set - Set ANTHROPIC_API_KEY environment variable") : 
							TEXT("✅ Set")))
						.ColorAndOpacity(ULLMService::GetApiKey(ELLMProvider::Anthropic).IsEmpty() ? 
							FLinearColor(1.0f, 0.3f, 0.3f) : FLinearColor(0.3f, 1.0f, 0.3f))
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 10)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				.Padding(10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(0.4f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("OpenAIApiKeyLabel", "OpenAI API Key:"))
						.Font(FAppStyle::GetFontStyle("BoldFont"))
					]
					+ SHorizontalBox::Slot()
					.FillWidth(0.6f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(ULLMService::GetApiKey(ELLMProvider::OpenAI).IsEmpty() ? 
							TEXT("❌ Not set - Set OPENAI_API_KEY environment variable") : 
							TEXT("✅ Set")))
						.ColorAndOpacity(ULLMService::GetApiKey(ELLMProvider::OpenAI).IsEmpty() ? 
							FLinearColor(1.0f, 0.3f, 0.3f) : FLinearColor(0.3f, 1.0f, 0.3f))
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 0, 0, 10)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				.Padding(10)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(0.4f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("GoogleApiKeyLabel", "Google API Key:"))
						.Font(FAppStyle::GetFontStyle("BoldFont"))
					]
					+ SHorizontalBox::Slot()
					.FillWidth(0.6f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(ULLMService::GetApiKey(ELLMProvider::Google).IsEmpty() ? 
							TEXT("❌ Not set - Set GOOGLE_API_KEY environment variable") : 
							TEXT("✅ Set")))
						.ColorAndOpacity(ULLMService::GetApiKey(ELLMProvider::Google).IsEmpty() ? 
							FLinearColor(1.0f, 0.3f, 0.3f) : FLinearColor(0.3f, 1.0f, 0.3f))
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0, 20, 0, 0)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("Notification.Background"))
				.BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.2f, 0.5f))
				.Padding(10)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("ApiKeysInstructions", "To set API keys, restart Unreal Editor with the environment variables set."))
					.AutoWrapText(true)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Right)
			.Padding(0, 20, 0, 0)
			[
				SNew(SButton)
				.Text(LOCTEXT("CloseButton", "Close"))
				.ButtonStyle(FAppStyle::Get(), "FlatButton.Success")
				.TextStyle(FAppStyle::Get(), "DialogButtonText")
				.OnClicked_Lambda([WeakWindow = TWeakPtr<SWindow>(SettingsWindow)]()
				{
					// Close the settings window
					if (TSharedPtr<SWindow> Window = WeakWindow.Pin())
					{
						FSlateApplication::Get().RequestDestroyWindow(Window.ToSharedRef());
					}
					return FReply::Handled();
				})
			]
		];
		
	SettingsWindow->SetContent(SettingsContent.ToSharedRef());
	
	// Show the window
	FSlateApplication::Get().AddWindow(SettingsWindow.ToSharedRef());
	
	return FReply::Handled();
}

FText SSceneGeniePanel::GetSelectedLLMText() const
{
	if (SelectedLLM.IsValid())
	{
		return FText::FromString(*SelectedLLM);
	}
	return LOCTEXT("NoLLMSelected", "Select LLM");
}

FString SSceneGeniePanel::GetProviderName(ELLMProvider Provider) const
{
	switch (Provider)
	{
		case ELLMProvider::Anthropic:
			return TEXT("Anthropic Claude");
		case ELLMProvider::OpenAI:
			return TEXT("OpenAI");
		case ELLMProvider::Google:
			return TEXT("Google Gemini");
		default:
			return TEXT("Unknown Provider");
	}
}

#undef LOCTEXT_NAMESPACE