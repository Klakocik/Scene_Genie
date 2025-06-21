// Copyright Epic Games, Inc. All Rights Reserved.

#include "SSceneGeniePanel.h"
#include "SceneGenieData.h"
#include "SceneGenieActionExecutor.h"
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
#include "Editor.h"
#include "LevelEditorViewport.h"
#include "EditorViewportClient.h"
#include "Engine/Selection.h"
#include "GameFramework/Actor.h"
#include "Landscape.h"
#include "LandscapeComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "SceneGenieActionExecutor.h"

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
				.Padding(0, 5, 0, 5)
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
						.Text(LOCTEXT("SendButton", "Send"))
					]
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
		// Add user message first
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
					.Text(FText::Format(LOCTEXT("UserPromptFormat", "User: {0}"), FText::FromString(UserPrompt)))
					.ColorAndOpacity(FLinearColor::White)
					.AutoWrapText(true)
				]
			];
		
		ConversationScrollBox->AddSlot()
		[
			MessageWidget.ToSharedRef()
		];
		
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
					.Text(FText::Format(LOCTEXT("MissingApiKey", "❌ Missing API key for {0}. Please set the environment variable."), 
						FText::FromString(GetProviderName(ModelConfig.Provider))))
					.ColorAndOpacity(FLinearColor::White)
					.AutoWrapText(true)
				]
			];
		
		ConversationScrollBox->AddSlot()
		[
			ErrorWidget.ToSharedRef()
		];
		
		// Auto scroll
		ConversationScrollBox->ScrollToEnd();
		
		// Reset the input field
		PromptInputBox->SetText(FText::GetEmpty());
		UserPrompt.Empty();
		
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
				.Text(FText::Format(LOCTEXT("UserPromptFormat", "User: {0}"), FText::FromString(UserPrompt)))
				.ColorAndOpacity(FLinearColor::White)
				.AutoWrapText(true)
			]
		];
	
	ConversationScrollBox->AddSlot()
	[
		MessageWidget.ToSharedRef()
	];
	
	// Create a response widget that can be updated with the actual response
	TSharedPtr<STextBlock> ResponseTextBlock;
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
				SAssignNew(ResponseTextBlock, STextBlock)
				.Text(FText::Format(LOCTEXT("ProcessingWith", "🤖 Processing with {0}..."), FText::FromString(ModelConfig.DisplayName)))
				.ColorAndOpacity(FLinearColor::White)
				.AutoWrapText(true)
			]
		];
	
	ConversationScrollBox->AddSlot()
	[
		ResponseWidget.ToSharedRef()
	];
	
	// Auto scroll
	ConversationScrollBox->ScrollToEnd();
	
	// Gather scene context
	FSceneGenieContext SceneContext = GatherSceneContext();
	
	// Log the full prompt being sent to LLM
	UE_LOG(LogTemp, Log, TEXT("=== FULL LLM PROMPT BEING SENT ==="));
	UE_LOG(LogTemp, Log, TEXT("User Prompt: %s"), *UserPrompt);
	UE_LOG(LogTemp, Log, TEXT("Selected Model: %s (%s)"), *ModelConfig.DisplayName, *GetProviderName(ModelConfig.Provider));
	UE_LOG(LogTemp, Log, TEXT("Dropped Assets Count: %d"), DroppedAssets.Num());
	for (int32 i = 0; i < DroppedAssets.Num(); i++)
	{
		if (DroppedAssets[i].IsValid())
		{
			UE_LOG(LogTemp, Log, TEXT("  Asset %d: %s (%s)"), i, *DroppedAssets[i]->AssetName, *DroppedAssets[i]->AssetPath);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Scene Context - Camera Position: %s"), *SceneContext.CameraPosition.ToString());
	UE_LOG(LogTemp, Log, TEXT("Scene Context - Has Selected Actor: %s"), SceneContext.bHasSelectedActor ? TEXT("true") : TEXT("false"));
	if (SceneContext.bHasSelectedActor)
	{
		UE_LOG(LogTemp, Log, TEXT("Scene Context - Selected Actor: %s (%s)"), *SceneContext.SelectedActorName, *SceneContext.SelectedActorType);
	}
	UE_LOG(LogTemp, Log, TEXT("Scene Context - Has Landscape: %s"), SceneContext.bHasLandscape ? TEXT("true") : TEXT("false"));
	UE_LOG(LogTemp, Log, TEXT("=== END FULL LLM PROMPT ==="));
	
	// Create HTTP request using the LLMService
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = ULLMService::CreateApiRequest(
		ModelConfig,
		UserPrompt,
		DroppedAssets,
		SceneContext
	);

	// Set up response handlers
	HttpRequest->OnProcessRequestComplete().BindLambda([this, ModelConfig, ResponseTextBlock](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid())
		{
			// Get the response body
			const FString ResponseBody = Response->GetContentAsString();
			
			// Log the response
			UE_LOG(LogTemp, Log, TEXT("LLM API response: %s"), *ResponseBody);
			
			// Update the response text to show the raw response
			if (ResponseTextBlock.IsValid())
			{
				ResponseTextBlock->SetText(FText::FromString(ResponseBody));
			}
			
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
			
			// Execute the actions if we have any
			if (Actions.Num() > 0)
			{
				// Update the response text to show we're processing actions
				TSharedPtr<SVerticalBox> UpdateWidget = SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(15, 2)
					[
						SNew(STextBlock)
						.Text(FText::Format(LOCTEXT("SceneGenieResponse", "🤖 {0} - Processing {1} actions..."),
							FText::FromString(ModelConfig.DisplayName),
							FText::AsNumber(Actions.Num())))
						.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
						.Font(FAppStyle::GetFontStyle("SmallFont"))
						.AutoWrapText(true)
					];

				ConversationScrollBox->AddSlot()
				[
					UpdateWidget.ToSharedRef()
				];
				
				// Get the world
				UWorld* World = GEditor->GetEditorWorldContext().World();
				
				// Execute actions
				USceneGenieActionExecutor::ExecuteActions(
					Actions,
					World,
					DroppedAssets,
					PlacedActorsMap,
					FOnActionExecutionUpdate::CreateLambda([this](const FString& UpdateMessage)
					{
						// Add action update to chat
						TSharedPtr<SVerticalBox> UpdateWidget = SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(15, 2)
							[
								SNew(STextBlock)
								.Text(FText::FromString(UpdateMessage))
								.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
								.Font(FAppStyle::GetFontStyle("SmallFont"))
								.AutoWrapText(true)
							];
						
						ConversationScrollBox->AddSlot()
						[
							UpdateWidget.ToSharedRef()
						];
						
						ConversationScrollBox->ScrollToEnd();
						
						// Update placed asset IDs list if this was a place action
						if (UpdateMessage.Contains(TEXT("Placed")))
						{
							// Extract asset ID from the message if possible
							// This is a simple approach - could be improved
							PlacedAssetIds.AddUnique(FString::Printf(TEXT("asset_%d"), PlacedAssetIds.Num()));
						}
					}),
					FOnActionExecutionComplete::CreateLambda([this, ResponseTextBlock](bool bSuccess, const FString& CompleteMessage)
					{
						// Add completion message
						TSharedPtr<SVerticalBox> CompleteWidget = SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(5)
							[
								SNew(SBorder)
								.Padding(10)
								.BorderImage(FAppStyle::GetBrush(bSuccess ? "ChatMessage.Other" : "Notification.Background"))
								.BorderBackgroundColor(bSuccess ? 
									FLinearColor(0.0f, 0.3f, 0.0f, 0.7f) : 
									FLinearColor(0.5f, 0.0f, 0.0f, 0.7f))
								[
									SNew(STextBlock)
									.Text(FText::FromString(CompleteMessage))
									.ColorAndOpacity(FLinearColor::White)
									.AutoWrapText(true)
								]
							];
						
						ConversationScrollBox->AddSlot()
						[
							CompleteWidget.ToSharedRef()
						];
						
						ConversationScrollBox->ScrollToEnd();
					})
				);
			}
			else
			{
				// No actions received - the response text already contains the raw response.
				// We can add a small message below it.
				TSharedPtr<SVerticalBox> NoActionsWidget = SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(15, 2)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("NoActionsGenerated", "🤖 No actions generated from the response."))
						.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
						.Font(FAppStyle::GetFontStyle("SmallFont"))
						.AutoWrapText(true)
					];

				ConversationScrollBox->AddSlot()
				[
					NoActionsWidget.ToSharedRef()
				];

				ConversationScrollBox->ScrollToEnd();
			}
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
			
			// Update response text with error and try local API as fallback
			if (ResponseTextBlock.IsValid())
			{
				ResponseTextBlock->SetText(FText::FromString(TEXT("❌ Failed to connect to API. Using local server as fallback...")));
				ResponseTextBlock->SetAutoWrapText(true);
			}
			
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
						                        if (ActionObject->TryGetStringField(TEXT("ActionName"), ActionName))
						{
							FSceneGenieAction Action(ActionName);
							
							const TSharedPtr<FJsonObject>* ParametersObject;
							if (ActionObject->TryGetObjectField(TEXT("Parameters"), ParametersObject))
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
			
			// Execute the actions if we have any
			if (Actions.Num() > 0)
			{
				// Show initial response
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
							.Text(FText::Format(LOCTEXT("SceneGenieLocalResponse", "🤖 Local Server - Processing {0} actions..."), 
								FText::AsNumber(Actions.Num())))
							.ColorAndOpacity(FLinearColor::White)
							.AutoWrapText(true)
						]
					];
				
				ConversationScrollBox->AddSlot()
				[
					ResponseWidget.ToSharedRef()
				];
				
				// Get the world
				UWorld* World = GEditor->GetEditorWorldContext().World();
				
				// Execute actions
				USceneGenieActionExecutor::ExecuteActions(
					Actions,
					World,
					DroppedAssets,
					PlacedActorsMap,
					FOnActionExecutionUpdate::CreateLambda([this](const FString& UpdateMessage)
					{
						// Add action update to chat
						TSharedPtr<SVerticalBox> UpdateWidget = SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(15, 2)
							[
								SNew(STextBlock)
								.Text(FText::FromString(UpdateMessage))
								.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
								.Font(FAppStyle::GetFontStyle("SmallFont"))
								.AutoWrapText(true)
							];
						
						ConversationScrollBox->AddSlot()
						[
							UpdateWidget.ToSharedRef()
						];
						
						ConversationScrollBox->ScrollToEnd();
						
						// Update placed asset IDs list if this was a place action
						if (UpdateMessage.Contains(TEXT("Placed")))
						{
							// Extract asset ID from the message if possible
							PlacedAssetIds.AddUnique(FString::Printf(TEXT("asset_%d"), PlacedAssetIds.Num()));
						}
					}),
					FOnActionExecutionComplete::CreateLambda([this](bool bSuccess, const FString& CompleteMessage)
					{
						// Add completion message
						TSharedPtr<SVerticalBox> CompleteWidget = SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(5)
							[
								SNew(SBorder)
								.Padding(10)
								.BorderImage(FAppStyle::GetBrush(bSuccess ? "ChatMessage.Other" : "Notification.Background"))
								.BorderBackgroundColor(bSuccess ? 
									FLinearColor(0.0f, 0.3f, 0.0f, 0.7f) : 
									FLinearColor(0.5f, 0.0f, 0.0f, 0.7f))
								[
									SNew(STextBlock)
									.Text(FText::FromString(CompleteMessage))
									.ColorAndOpacity(FLinearColor::White)
									.AutoWrapText(true)
								]
							];
						
						ConversationScrollBox->AddSlot()
						[
							CompleteWidget.ToSharedRef()
						];
						
						ConversationScrollBox->ScrollToEnd();
					})
				);
			}
			else
			{
				// No actions received
				TSharedPtr<SVerticalBox> NoActionsWidget = SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(5)
					[
						SNew(SBorder)
						.Padding(10)
						.BorderImage(FAppStyle::GetBrush("ChatMessage.Other"))
						.BorderBackgroundColor(FLinearColor(0.3f, 0.3f, 0.0f, 0.7f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("🤖 No actions generated. Try providing more specific instructions or ensure assets are loaded.")))
							.ColorAndOpacity(FLinearColor::White)
							.AutoWrapText(true)
						]
					];
				
				ConversationScrollBox->AddSlot()
				[
					NoActionsWidget.ToSharedRef()
				];
				
				ConversationScrollBox->ScrollToEnd();
			}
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
						.AutoWrapText(true)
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
		.ClientSize(FVector2D(800, 400))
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
				SNew(STextBlock)
				.Text(LOCTEXT("ApiKeysInstructions", "To set API keys, restart Unreal Editor with the environment variables set."))
				.AutoWrapText(true)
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

FSceneGenieContext SSceneGeniePanel::GatherSceneContext() const
{
	FSceneGenieContext Context;
	
	// Get the active viewport
	if (GEditor)
	{
		// Get the active level viewport
		FLevelEditorViewportClient* ViewportClient = nullptr;
		for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
		{
			if (Client && Client->Viewport && Client->Viewport->HasFocus())
			{
				ViewportClient = Client;
				break;
			}
		}
		
		// If no focused viewport, try to get the first one
		if (!ViewportClient && GEditor->GetLevelViewportClients().Num() > 0)
		{
			ViewportClient = GEditor->GetLevelViewportClients()[0];
		}
		
		// Extract camera information
		if (ViewportClient)
		{
			Context.CameraPosition = ViewportClient->GetViewLocation();
			Context.CameraDirection = ViewportClient->GetViewRotation().Vector();
			Context.CameraUp = ViewportClient->GetViewRotation().RotateVector(FVector::UpVector);
		}
		
		// Get selected actor information
		USelection* Selection = GEditor->GetSelectedActors();
		if (Selection && Selection->Num() > 0)
		{
			// Get the first selected actor
			AActor* SelectedActor = Cast<AActor>(Selection->GetSelectedObject(0));
			if (SelectedActor)
			{
				Context.bHasSelectedActor = true;
				Context.SelectedActorName = SelectedActor->GetActorLabel();
				Context.SelectedActorType = SelectedActor->GetClass()->GetName();
				Context.SelectedActorPosition = SelectedActor->GetActorLocation();
				
				// Get actor bounds
				FBox Bounds = SelectedActor->GetComponentsBoundingBox();
				Context.SelectedActorBoundsMin = Bounds.Min;
				Context.SelectedActorBoundsMax = Bounds.Max;
			}
		}
		
		// Get world information
		if (UWorld* World = GEditor->GetEditorWorldContext().World())
		{
			// Get world bounds
			FBox WorldBounds(ForceInit);
			for (TActorIterator<AActor> ActorIt(World); ActorIt; ++ActorIt)
			{
				AActor* Actor = *ActorIt;
				if (Actor && !Actor->IsHiddenEd() && Actor->IsEditable())
				{
					WorldBounds += Actor->GetComponentsBoundingBox();
				}
			}
			
			if (WorldBounds.IsValid)
			{
				Context.WorldBoundsMin = WorldBounds.Min;
				Context.WorldBoundsMax = WorldBounds.Max;
			}
			
			// Check for landscape
			for (TActorIterator<ALandscape> LandscapeIt(World); LandscapeIt; ++LandscapeIt)
			{
				ALandscape* Landscape = *LandscapeIt;
				if (Landscape)
				{
					Context.bHasLandscape = true;
					
					// Sample landscape heights at various points
					// Create a grid of sample points around the camera position
					const float SampleRadius = 5000.0f; // 50 meters
					const int32 SampleCount = 5; // 5x5 grid
					
					for (int32 X = -SampleCount/2; X <= SampleCount/2; X++)
					{
						for (int32 Y = -SampleCount/2; Y <= SampleCount/2; Y++)
						{
							FVector SampleLocation = Context.CameraPosition;
							SampleLocation.X += X * (SampleRadius / SampleCount);
							SampleLocation.Y += Y * (SampleRadius / SampleCount);
							
							// Get landscape height at this location
							FVector LandscapeLocation = Landscape->GetActorLocation();
							FVector LocalPos = Landscape->GetTransform().InverseTransformPosition(SampleLocation);
							
							float Height = Landscape->GetHeightAtLocation(SampleLocation).Get(SampleLocation.Z);
							
							Context.LandscapeHeightSamples.Add(FVector(SampleLocation.X, SampleLocation.Y, Height));
						}
					}
					
					break; // Only process first landscape
				}
			}
		}
	}
	
	// Add previously placed asset IDs
	Context.PlacedAssetIds = PlacedAssetIds;
	
	return Context;
}

#undef LOCTEXT_NAMESPACE