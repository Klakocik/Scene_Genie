// Copyright Epic Games, Inc. All Rights Reserved.

#include "SSceneGeniePanel.h"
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
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Json/Public/Dom/JsonObject.h"
#include "Json/Public/Serialization/JsonReader.h"
#include "Json/Public/Serialization/JsonSerializer.h"

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

void SSceneGeniePanel::Construct(const FArguments& InArgs)
{
	// Populate data models
	LLMOptions.Add(MakeShareable(new FString(TEXT("GPT-4 Turbo"))));
	LLMOptions.Add(MakeShareable(new FString(TEXT("Claude 3 Opus"))));
	LLMOptions.Add(MakeShareable(new FString(TEXT("Gemini 1.5 Pro"))));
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
				UE_LOG(LogTemp, Log, TEXT("Processed asset: %s, Type: %s"), 
					*ProcessedAssetData->AssetName, 
					*UEnum::GetValueAsString(ProcessedAssetData->AssetType));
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
	
	// Log the full JSON payload
	UE_LOG(LogTemp, Log, TEXT("Scene Genie outgoing JSON payload: %s"), *JsonPayload);
	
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
						.Text(FText::Format(LOCTEXT("SceneGenieResponse", "Received {0} actions from server"), FText::AsNumber(Actions.Num())))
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
	
	// Reset the input field
	PromptInputBox->SetText(FText::GetEmpty());
	UserPrompt.Empty();
	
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

FText SSceneGeniePanel::GetSelectedLLMText() const
{
	if (SelectedLLM.IsValid())
	{
		return FText::FromString(*SelectedLLM);
	}
	return LOCTEXT("NoLLMSelected", "Select LLM");
}

#undef LOCTEXT_NAMESPACE