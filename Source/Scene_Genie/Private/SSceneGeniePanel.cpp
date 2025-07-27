// Copyright Epic Games, Inc. All Rights Reserved.

#include "SSceneGeniePanel.h"
#include "SceneGenieData.h"
#include "SceneGenieActionExecutor.h"
#include "Scene_Genie.h"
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
#include "Editor/UnrealEdEngine.h"
#include "GameFramework/Actor.h"
#include "Landscape.h"
#include "LandscapeComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "SceneGenieActionExecutor.h"
#include "Engine/Light.h"
#include "Components/LightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/SpotLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Scene.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "RenderResource.h"
#include "Stats/Stats.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Slate/SceneViewport.h"
#include "Internationalization/BreakIterator.h"

#define LOCTEXT_NAMESPACE "FScene_GenieModule"

void SSceneGeniePanel::Construct(const FArguments& InArgs)
{
	// Initialize LLM Service
	ULLMService::Initialize();
	
	// Initialize UE5 native thumbnail system - use shared pool from module
	ThumbnailPool = FScene_GenieModule::GetSharedThumbnailPool();
	if (!ThumbnailPool.IsValid())
	{
		// Fallback to creating our own pool if module pool is not available
		ThumbnailPool = MakeShared<FAssetThumbnailPool>(256);
	}
	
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
							.AutoWrapText(true)
						]
						+ SSplitter::Slot()
						.Value(0.4f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(5, 3, 5, 2)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.FillWidth(1.0f)
								[
									SNew(STextBlock)
									.Text(LOCTEXT("DroppedAssetsLabel", "Dropped Assets:"))
									.Font(FAppStyle::GetFontStyle("ContentBrowser.TopBar.Font"))
									.ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f, 1.0f))
								]
								+ SHorizontalBox::Slot()
								.AutoWidth()
								[
									SNew(STextBlock)
									.Text_Lambda([this]() -> FText {
										return FText::AsNumber(DroppedAssets.Num());
									})
									.Font(FAppStyle::GetFontStyle("ContentBrowser.TopBar.Font"))
									.ColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f))
								]
							]
							+ SVerticalBox::Slot()
							.FillHeight(1.0f)
							[
								SNew(SBorder)
								.BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
								.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 1.0f))
								.Padding(4)
								[
									SAssignNew(AssetTileView, STileView<TSharedPtr<FSceneGenieAssetData>>)
									.ListItemsSource(&DroppedAssets)
									.OnGenerateTile(this, &SSceneGeniePanel::OnGenerateTileForAssetList)
									.ItemHeight(130) // Updated to match new tile height
									.ItemWidth(90)
									.ItemAlignment(EListItemAlignment::LeftAligned)
									.SelectionMode(ESelectionMode::Single)
									.ScrollbarVisibility(EVisibility::Visible)
									.ClearSelectionOnClick(false)
									.WheelScrollMultiplier(2)
								]
							]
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
		bool bAnyAssetAdded = false;
		
		for (const FAssetData& Asset : AssetDragDropOp->GetAssets())
		{
			// Validate asset data first
			if (!Asset.IsValid() || Asset.IsRedirector())
			{
				UE_LOG(LogTemp, Warning, TEXT("Skipping invalid or redirector asset: %s"), *Asset.GetObjectPathString());
				continue;
			}

			// Process the asset using the asset processor
			TSharedPtr<FSceneGenieAssetData> ProcessedAssetData = USceneGenieAssetProcessor::ProcessAsset(Asset);
			
			// Validate processed asset data thoroughly
			if (ProcessedAssetData.IsValid() && ProcessedAssetData.Get() && 
				!ProcessedAssetData->AssetName.IsEmpty() && 
				!ProcessedAssetData->AssetPath.IsEmpty())
			{
				// Analyze enhanced properties
				AnalyzeAssetProperties(ProcessedAssetData);
				
				// Double-check the asset data is still valid after analysis
				if (ProcessedAssetData.IsValid() && ProcessedAssetData.Get())
				{
					DroppedAssets.Add(ProcessedAssetData);
					FString AssetTypeString = UEnum::GetValueAsString(ProcessedAssetData->AssetType);
					UE_LOG(LogTemp, Log, TEXT("Successfully processed asset: %s, Type: %s"), 
						*ProcessedAssetData->AssetName, 
						*AssetTypeString);
					bAnyAssetAdded = true;
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("Asset data became invalid after analysis: %s"), *Asset.GetObjectPathString());
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Failed to process asset or invalid processed data: %s"), *Asset.GetObjectPathString());
			}
		}

		// Only refresh if we actually added assets
		if (bAnyAssetAdded && AssetTileView.IsValid())
		{
			AssetTileView->RequestListRefresh();
			AssetTileView->ScrollToBottom();
			UE_LOG(LogTemp, Log, TEXT("Refreshed tile view with %d total assets"), DroppedAssets.Num());
		}
		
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
	UE_LOG(LogTemp, Log, TEXT("Scene Context - Selected Actors Count: %d"), SceneContext.SelectedActors.Num());
	for (const FSceneGenieSelectedActorInfo& SelectedActor : SceneContext.SelectedActors)
	{
		UE_LOG(LogTemp, Log, TEXT("Scene Context - Selected Actor: %s (%s)"), *SelectedActor.Name, *SelectedActor.Type);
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
	
	// Log detailed asset data being sent to local API
	FString DetailedAssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(DroppedAssets);
	UE_LOG(LogTemp, Log, TEXT("=== DETAILED ASSET DATA BEING SENT TO LOCAL API ==="));
	UE_LOG(LogTemp, Log, TEXT("%s"), *DetailedAssetsJson);
	UE_LOG(LogTemp, Log, TEXT("=== END DETAILED ASSET DATA ==="));
	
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
	
	// Clean up thumbnail cache to prevent memory leaks
	CleanupThumbnailCache();
	
	// Refresh both views
	if (AssetListView.IsValid())
	{
		AssetListView->RequestListRefresh();
	}
	if (AssetTileView.IsValid())
	{
		AssetTileView->RequestListRefresh();
	}
	
	UE_LOG(LogTemp, Log, TEXT("Cleared all assets and cleaned up thumbnail cache"));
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
	FLevelEditorViewportClient* ViewportClient = nullptr;
	if (GEditor)
	{
		// Get the active level viewport - try multiple approaches
		TArray<FLevelEditorViewportClient*> ViewportClients = GEditor->GetLevelViewportClients();
		
		UE_LOG(LogTemp, Log, TEXT("GatherSceneContext: Found %d viewport clients"), ViewportClients.Num());
		
		// First, try to get the focused viewport
		for (FLevelEditorViewportClient* Client : ViewportClients)
		{
			if (Client && Client->Viewport)
			{
				FIntPoint Size = Client->Viewport->GetSizeXY();
				UE_LOG(LogTemp, Log, TEXT("Viewport client size: %dx%d, has focus: %s"), 
					Size.X, Size.Y, Client->Viewport->HasFocus() ? TEXT("true") : TEXT("false"));
				
				if (Client->Viewport->HasFocus() && Size.X > 0 && Size.Y > 0)
				{
					ViewportClient = Client;
					UE_LOG(LogTemp, Log, TEXT("Found focused viewport client with size %dx%d"), Size.X, Size.Y);
					break;
				}
			}
		}
		
		// If no focused viewport, try to get the largest valid one
		if (!ViewportClient)
		{
			int32 LargestArea = 0;
			for (FLevelEditorViewportClient* Client : ViewportClients)
			{
				if (Client && Client->Viewport)
				{
					FIntPoint Size = Client->Viewport->GetSizeXY();
					int32 Area = Size.X * Size.Y;
					
					if (Size.X > 0 && Size.Y > 0 && Area > LargestArea)
					{
						ViewportClient = Client;
						LargestArea = Area;
						UE_LOG(LogTemp, Log, TEXT("Found larger viewport client with size %dx%d (area: %d)"), Size.X, Size.Y, Area);
					}
				}
			}
		}
		
		// If still no viewport, try the active viewport tab
		if (!ViewportClient && GEditor->GetActiveViewport())
		{
			FViewport* ActiveViewport = GEditor->GetActiveViewport();
			for (FLevelEditorViewportClient* Client : ViewportClients)
			{
				if (Client && Client->Viewport == ActiveViewport)
				{
					FIntPoint Size = Client->Viewport->GetSizeXY();
					if (Size.X > 0 && Size.Y > 0)
					{
						ViewportClient = Client;
						UE_LOG(LogTemp, Log, TEXT("Found active viewport client with size %dx%d"), Size.X, Size.Y);
						break;
					}
				}
			}
		}
		
		if (!ViewportClient)
		{
			UE_LOG(LogTemp, Warning, TEXT("No valid viewport client found after all attempts!"));
		}
		else
		{
			FIntPoint FinalSize = ViewportClient->Viewport->GetSizeXY();
			UE_LOG(LogTemp, Log, TEXT("Selected viewport client with final size: %dx%d"), FinalSize.X, FinalSize.Y);
		}
		
		// Extract camera information
		if (ViewportClient)
		{
			Context.CameraPosition = ViewportClient->GetViewLocation();
			Context.CameraDirection = ViewportClient->GetViewRotation().Vector();
			Context.CameraUp = ViewportClient->GetViewRotation().RotateVector(FVector::UpVector);
			
			// Capture viewport screenshot
			Context.ViewportScreenshotBase64 = CaptureViewportScreenshot(ViewportClient, Context.VisibleSelectedActors, Context.SelectedActorScreenPositions);
			
			// Log if screenshot was captured
			if (!Context.ViewportScreenshotBase64.IsEmpty())
			{
				UE_LOG(LogTemp, Log, TEXT("Successfully captured viewport screenshot (256x256)"));
				UE_LOG(LogTemp, Log, TEXT("Visible selected actors: %d"), Context.VisibleSelectedActors.Num());
			}
		}
		
		// Get selected actors information
		USelection* Selection = GEditor->GetSelectedActors();
		if (Selection && Selection->Num() > 0)
		{
			for (FSelectionIterator It(*Selection); It; ++It)
			{
				AActor* SelectedActor = Cast<AActor>(*It);
				if (SelectedActor)
				{
					FSceneGenieSelectedActorInfo ActorInfo;
					ActorInfo.Name = SelectedActor->GetActorLabel();
					ActorInfo.Type = SelectedActor->GetClass()->GetName();
					ActorInfo.Position = SelectedActor->GetActorLocation();
					
					// Get actor bounds
					FBox Bounds = SelectedActor->GetComponentsBoundingBox();
					ActorInfo.BoundsMin = Bounds.Min;
					ActorInfo.BoundsMax = Bounds.Max;
					
					// Calculate pivot offset (from bounds center to actor location)
					FVector BoundsCenter = Bounds.GetCenter();
					ActorInfo.PivotOffset = SelectedActor->GetActorLocation() - BoundsCenter;
					
					// Get actor rotation
					ActorInfo.Rotation = SelectedActor->GetActorRotation();
					
					Context.SelectedActors.Add(ActorInfo);
				}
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
	

	
	// Get the world for enhanced context gathering
	if (UWorld* World = GEditor->GetEditorWorldContext().World())
	{
		// Gather enhanced context data
		Context.Composition = GatherSceneComposition(World, ViewportClient);
		Context.Environment = GatherEnvironmentInfo(World);
		Context.Lighting = GatherLightingInfo(World);
		Context.Performance = GatherPerformanceState(World);
	}
	
	// Get viewport information
	if (ViewportClient)
	{
		Context.ViewportFOV = ViewportClient->ViewFOV;
		Context.ViewportAspectRatio = ViewportClient->AspectRatio;
		
		// Get grid snap size
		Context.GridSnapSize = GEditor->GetGridSize();
	}
	
	return Context;
}

FSceneGenieComposition SSceneGeniePanel::GatherSceneComposition(UWorld* World, FLevelEditorViewportClient* ViewportClient) const
{
	FSceneGenieComposition Composition;
	
	if (!World)
	{
		UE_LOG(LogTemp, Warning, TEXT("GatherSceneComposition: World is null!"));
		return Composition;
	}
	
	if (!ViewportClient)
	{
		UE_LOG(LogTemp, Warning, TEXT("GatherSceneComposition: ViewportClient is null! No viewport filtering will be applied."));
		return Composition;
	}
	
	// Get viewport frustum for visibility culling
	FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
		ViewportClient->Viewport,
		ViewportClient->GetScene(),
		ViewportClient->EngineShowFlags)
		.SetRealtimeUpdate(ViewportClient->IsRealtime()));

	FSceneView* View = ViewportClient->CalcSceneView(&ViewFamily);
	if (!View) 
	{
		UE_LOG(LogTemp, Warning, TEXT("GatherSceneComposition: Failed to create scene view!"));
		return Composition;
	}
	
	UE_LOG(LogTemp, Log, TEXT("GatherSceneComposition: Starting viewport frustum culling..."));

	FVector TotalPosition = FVector::ZeroVector;
	int32 VisibleActorCount = 0;
	int32 TotalActorCount = 0;
	int32 SkippedSystemActors = 0;
	
	// Only collect actors visible in viewport
	for (TActorIterator<AActor> ActorIt(World); ActorIt; ++ActorIt)
	{
		AActor* Actor = *ActorIt;
		TotalActorCount++;
		
		if (!Actor || Actor->IsHiddenEd() || !Actor->IsEditable()) continue;
		
		// Skip actors that are too far or not relevant for placement context
		FString ActorClassName = Actor->GetClass()->GetName();
		if (ActorClassName == TEXT("WorldSettings") || 
			ActorClassName == TEXT("LandscapeGizmoActiveActor") ||
			ActorClassName.Contains(TEXT("Volume")) ||
			ActorClassName.Contains(TEXT("Light")) && !ActorClassName.Contains(TEXT("LightMass")))
		{
			SkippedSystemActors++;
			continue; // Skip system actors and lights (except lightmass)
		}
		
		// Check if actor is visible in viewport with distance culling
		FBox ActorBounds = Actor->GetComponentsBoundingBox();
		FVector ActorCenter = ActorBounds.GetCenter();
		FVector CameraPos = ViewportClient->GetViewLocation();
		float DistanceToCamera = FVector::Dist(ActorCenter, CameraPos);
		
		// Very aggressive distance-based culling: only include actors within 50m (5,000 units)
		const float MaxViewDistance = 5000.0f;
		
		if (ActorBounds.IsValid && 
			DistanceToCamera < MaxViewDistance &&
			View->ViewFrustum.IntersectBox(ActorCenter, ActorBounds.GetExtent()))
		{
			FSceneGenieMinimalActorInfo ActorInfo;
			ActorInfo.ActorClass = ActorClassName;
			ActorInfo.ActorName = Actor->GetActorLabel();
			ActorInfo.Location = Actor->GetActorLocation();
			ActorInfo.BoxSize = ActorBounds.GetSize();
			
			Composition.ViewportActors.Add(ActorInfo);
			TotalPosition += ActorInfo.Location;
			VisibleActorCount++;
		}
	}
	
	// Calculate center of mass from visible actors
	if (VisibleActorCount > 0)
	{
		Composition.SceneCenterOfMass = TotalPosition / VisibleActorCount;
	}
	Composition.VisibleActorCount = VisibleActorCount;
	
	UE_LOG(LogTemp, Log, TEXT("GatherSceneComposition: Processed %d total actors, skipped %d system actors, found %d viewport-visible actors"), 
		TotalActorCount, SkippedSystemActors, VisibleActorCount);
	
	return Composition;
}

FSceneGenieEnvironment SSceneGeniePanel::GatherEnvironmentInfo(UWorld* World) const
{
	FSceneGenieEnvironment Environment;
	
	if (!World) return Environment;
	
	// Analyze scene to determine environment type
	bool bHasLandscape = false;
	bool bHasSkylight = false;
	bool bHasEnclosedSpace = false;
	int32 IndoorIndicators = 0;
	int32 OutdoorIndicators = 0;
	
	// Check for landscape
	for (TActorIterator<ALandscape> It(World); It; ++It)
	{
		bHasLandscape = true;
		OutdoorIndicators += 3;
		break;
	}
	
	// Check for skylight
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		bHasSkylight = true;
		OutdoorIndicators += 2;
		break;
	}
	
	// Check for directional light (sun)
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		OutdoorIndicators++;
		break;
	}
	
	// Analyze architectural elements
	TArray<FString> MaterialNames;
	TArray<float> ObjectScales;
	
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		AStaticMeshActor* MeshActor = *It;
		if (MeshActor && MeshActor->GetStaticMeshComponent())
		{
			// Get scale
			FVector Scale = MeshActor->GetActorScale3D();
			float AvgScale = (Scale.X + Scale.Y + Scale.Z) / 3.0f;
			ObjectScales.Add(AvgScale);
			
			// Check materials
			if (UStaticMesh* Mesh = MeshActor->GetStaticMeshComponent()->GetStaticMesh())
			{
				for (const FStaticMaterial& Material : Mesh->GetStaticMaterials())
				{
					if (Material.MaterialInterface)
					{
						FString MaterialName = Material.MaterialInterface->GetName();
						MaterialNames.Add(MaterialName);
						
						// Simple heuristics for indoor/outdoor
						if (MaterialName.Contains(TEXT("Floor")) || MaterialName.Contains(TEXT("Ceiling")) || 
							MaterialName.Contains(TEXT("Wall")) || MaterialName.Contains(TEXT("Interior")))
						{
							IndoorIndicators++;
						}
						else if (MaterialName.Contains(TEXT("Grass")) || MaterialName.Contains(TEXT("Rock")) || 
								 MaterialName.Contains(TEXT("Tree")) || MaterialName.Contains(TEXT("Sky")))
						{
							OutdoorIndicators++;
						}
					}
				}
			}
		}
	}
	
	// Determine environment type
	if (IndoorIndicators > OutdoorIndicators * 2)
	{
		Environment.EnvironmentType = TEXT("Indoor");
	}
	else if (OutdoorIndicators > IndoorIndicators * 2)
	{
		Environment.EnvironmentType = TEXT("Outdoor");
	}
	else if (IndoorIndicators > 0 && OutdoorIndicators > 0)
	{
		Environment.EnvironmentType = TEXT("Mixed");
	}
	
	// Calculate average object scale
	if (ObjectScales.Num() > 0)
	{
		float TotalScale = 0.0f;
		for (float Scale : ObjectScales)
		{
			TotalScale += Scale;
		}
		Environment.AverageObjectScale = TotalScale / ObjectScales.Num();
	}
	
	// Determine architectural style based on materials and meshes
	// This is simplified - in a real implementation you'd want more sophisticated analysis
	if (MaterialNames.Num() > 0)
	{
		int32 ModernCount = 0;
		int32 MedievalCount = 0;
		int32 SciFiCount = 0;
		
		for (const FString& MatName : MaterialNames)
		{
			if (MatName.Contains(TEXT("Concrete")) || MatName.Contains(TEXT("Glass")) || 
				MatName.Contains(TEXT("Metal")) || MatName.Contains(TEXT("Modern")))
			{
				ModernCount++;
			}
			else if (MatName.Contains(TEXT("Stone")) || MatName.Contains(TEXT("Wood")) || 
					 MatName.Contains(TEXT("Medieval")) || MatName.Contains(TEXT("Castle")))
			{
				MedievalCount++;
			}
			else if (MatName.Contains(TEXT("Tech")) || MatName.Contains(TEXT("Sci")) || 
					 MatName.Contains(TEXT("Neon")) || MatName.Contains(TEXT("Emissive")))
			{
				SciFiCount++;
			}
		}
		
		if (ModernCount > MedievalCount && ModernCount > SciFiCount)
		{
			Environment.ArchitecturalStyle = TEXT("Modern");
		}
		else if (MedievalCount > ModernCount && MedievalCount > SciFiCount)
		{
			Environment.ArchitecturalStyle = TEXT("Medieval");
		}
		else if (SciFiCount > 0)
		{
			Environment.ArchitecturalStyle = TEXT("SciFi");
		}
	}
	
	// Get dominant materials (top 5 most common)
	TMap<FString, int32> MaterialFrequency;
	for (const FString& Mat : MaterialNames)
	{
		MaterialFrequency.FindOrAdd(Mat)++;
	}
	
	MaterialFrequency.ValueSort([](int32 A, int32 B) { return A > B; });
	
	int32 Count = 0;
	for (const auto& Pair : MaterialFrequency)
	{
		Environment.DominantMaterials.Add(Pair.Key);
		if (++Count >= 5) break;
	}
	
	return Environment;
}

FSceneGenieLighting SSceneGeniePanel::GatherLightingInfo(UWorld* World) const
{
	FSceneGenieLighting Lighting;
	
	if (!World) return Lighting;
	
	// Gather light sources
	for (TActorIterator<ALight> It(World); It; ++It)
	{
		ALight* Light = *It;
		if (Light && Light->GetLightComponent())
		{
			FVector Position = Light->GetActorLocation();
			Lighting.LightPositions.Add(Position);
			
			// Determine light type
			if (Cast<ADirectionalLight>(Light))
			{
				Lighting.LightTypes.Add(TEXT("Directional"));
				
				// Estimate time of day from sun angle
				FRotator Rotation = Light->GetActorRotation();
				float Pitch = Rotation.Pitch;
				// Simple mapping: -90 (sunrise) to 0 (noon) to 90 (sunset)
				Lighting.TimeOfDay = FMath::GetMappedRangeValueClamped(
					FVector2D(-90.0f, 90.0f),
					FVector2D(6.0f, 18.0f),
					Pitch
				);
			}
			else if (Cast<APointLight>(Light))
			{
				Lighting.LightTypes.Add(TEXT("Point"));
			}
			else if (Cast<ASpotLight>(Light))
			{
				Lighting.LightTypes.Add(TEXT("Spot"));
			}
			
			// Get light color
			ULightComponent* LightComp = Light->GetLightComponent();
			FLinearColor LightColor = LightComp->GetLightColor();
			
			// Update dominant light color (weighted average)
			static int32 LightCount = 0;
			if (LightCount == 0)
			{
				Lighting.DominantLightColor = LightColor;
			}
			else
			{
				Lighting.DominantLightColor = (Lighting.DominantLightColor * LightCount + LightColor) / (LightCount + 1);
			}
			LightCount++;
		}
	}
	
	// Check for skylight
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		ASkyLight* SkyLight = *It;
		if (SkyLight)
		{
			if (USkyLightComponent* SkyLightComp = SkyLight->GetLightComponent())
			{
				Lighting.LightTypes.Add(TEXT("Sky"));
				Lighting.SkyLightIntensity = SkyLightComp->Intensity;
			}
		}
	}
	
	// Check for fog
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		AExponentialHeightFog* Fog = *It;
		if (Fog)
		{
			if (UExponentialHeightFogComponent* FogComp = Fog->GetComponent())
			{
				Lighting.FogDensity = FogComp->FogDensity;
			}
		}
	}
	
	// Check for post-process effects
	for (TActorIterator<APostProcessVolume> It(World); It; ++It)
	{
		APostProcessVolume* PPVolume = *It;
		if (PPVolume && PPVolume->bEnabled)
		{
			// Check which effects are enabled
			const FPostProcessSettings& Settings = PPVolume->Settings;
			
			if (Settings.bOverride_BloomIntensity && Settings.BloomIntensity > 0)
			{
				Lighting.ActivePostProcessEffects.Add(TEXT("Bloom"));
			}
			if (Settings.bOverride_AutoExposureMethod)
			{
				Lighting.ActivePostProcessEffects.Add(TEXT("AutoExposure"));
			}
			if (Settings.bOverride_AmbientOcclusionIntensity && Settings.AmbientOcclusionIntensity > 0)
			{
				Lighting.ActivePostProcessEffects.Add(TEXT("AmbientOcclusion"));
			}
			if (Settings.bOverride_MotionBlurAmount && Settings.MotionBlurAmount > 0)
			{
				Lighting.ActivePostProcessEffects.Add(TEXT("MotionBlur"));
			}
		}
	}
	
	return Lighting;
}

FSceneGeniePerformanceState SSceneGeniePanel::GatherPerformanceState(UWorld* World) const
{
	FSceneGeniePerformanceState Performance;
	
	if (!World) return Performance;
	
	// Gather performance metrics from all actors
	int32 TotalTriangles = 0;
	int32 TotalDrawCalls = 0;
	float TotalTextureMemory = 0.0f;
	
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || Actor->IsHiddenEd() || !Actor->IsEditable()) continue;
		
		// Get all primitive components
		TArray<UPrimitiveComponent*> PrimitiveComponents;
		Actor->GetComponents<UPrimitiveComponent>(PrimitiveComponents);
		
		for (UPrimitiveComponent* PrimComp : PrimitiveComponents)
		{
			if (!PrimComp || !PrimComp->IsVisible()) continue;
			
			// Get triangle count
			if (UStaticMeshComponent* StaticMeshComp = Cast<UStaticMeshComponent>(PrimComp))
			{
				if (UStaticMesh* StaticMesh = StaticMeshComp->GetStaticMesh())
				{
					if (StaticMesh->GetRenderData() && StaticMesh->GetRenderData()->LODResources.Num() > 0)
					{
						// Use LOD 0 for highest detail count
						const FStaticMeshLODResources& LODResource = StaticMesh->GetRenderData()->LODResources[0];
						TotalTriangles += LODResource.GetNumTriangles();
						
						// Estimate draw calls (one per material)
						TotalDrawCalls += StaticMesh->GetStaticMaterials().Num();
					}
				}
			}
			
			// Estimate texture memory (simplified)
			TArray<UMaterialInterface*> Materials;
			PrimComp->GetUsedMaterials(Materials);
			for (UMaterialInterface* Material : Materials)
			{
				if (Material)
				{
					// This is a rough estimate - real texture memory calculation is complex
					TotalTextureMemory += 4.0f; // Assume 4MB per material as baseline
				}
			}
		}
	}
	
	Performance.CurrentPolyCount = TotalTriangles;
	Performance.CurrentDrawCalls = TotalDrawCalls;
	Performance.CurrentTextureMemoryMB = TotalTextureMemory;
	
	// Set performance tier based on current metrics
	if (TotalTriangles < 500000 && TotalDrawCalls < 1000)
	{
		Performance.PerformanceTier = TEXT("Low");
		Performance.TargetPolyBudget = 500000;
		Performance.TargetDrawCallBudget = 1000;
	}
	else if (TotalTriangles < 1000000 && TotalDrawCalls < 3000)
	{
		Performance.PerformanceTier = TEXT("Medium");
		Performance.TargetPolyBudget = 1000000;
		Performance.TargetDrawCallBudget = 3000;
	}
	else if (TotalTriangles < 3000000 && TotalDrawCalls < 5000)
	{
		Performance.PerformanceTier = TEXT("High");
		Performance.TargetPolyBudget = 3000000;
		Performance.TargetDrawCallBudget = 5000;
	}
	else
	{
		Performance.PerformanceTier = TEXT("Ultra");
		Performance.TargetPolyBudget = 5000000;
		Performance.TargetDrawCallBudget = 10000;
	}
	
	return Performance;
}

void SSceneGeniePanel::AnalyzeAssetProperties(TSharedPtr<FSceneGenieAssetData> AssetData) const
{
	if (!AssetData.IsValid()) return;
	
	// Analyze based on asset type and name
	const FString& AssetName = AssetData->AssetName;
	const FString& AssetPath = AssetData->AssetPath;
	
	// Semantic analysis based on naming conventions
	FSceneGenieSemanticInfo& Semantic = AssetData->SemanticInfo;
	
	// Determine usage context
	if (AssetName.Contains(TEXT("Interior")) || AssetName.Contains(TEXT("Indoor")) || 
		AssetName.Contains(TEXT("Room")) || AssetName.Contains(TEXT("Furniture")))
	{
		Semantic.UsageContext = ESceneGenieUsageContext::Indoor;
	}
	else if (AssetName.Contains(TEXT("Outdoor")) || AssetName.Contains(TEXT("Exterior")) || 
			 AssetName.Contains(TEXT("Tree")) || AssetName.Contains(TEXT("Rock")))
	{
		Semantic.UsageContext = ESceneGenieUsageContext::Outdoor;
	}
	else if (AssetName.Contains(TEXT("Prop")) || AssetName.Contains(TEXT("Decoration")))
	{
		Semantic.UsageContext = ESceneGenieUsageContext::Prop;
	}
	else if (AssetName.Contains(TEXT("Building")) || AssetName.Contains(TEXT("Wall")) || 
			 AssetName.Contains(TEXT("Floor")) || AssetName.Contains(TEXT("Ceiling")))
	{
		Semantic.UsageContext = ESceneGenieUsageContext::Architectural;
	}
	
	// Add tags based on asset name analysis
	TArray<FString> Keywords = {
		TEXT("Modern"), TEXT("Medieval"), TEXT("SciFi"), TEXT("Fantasy"),
		TEXT("Wood"), TEXT("Metal"), TEXT("Stone"), TEXT("Glass"),
		TEXT("Large"), TEXT("Small"), TEXT("Damaged"), TEXT("Clean")
	};
	
	for (const FString& Keyword : Keywords)
	{
		if (AssetName.Contains(Keyword))
		{
			Semantic.Tags.Add(Keyword);
		}
	}
	
	// Determine theme
	if (AssetName.Contains(TEXT("Modern")) || AssetName.Contains(TEXT("Contemporary")))
	{
		Semantic.Theme = TEXT("Modern");
	}
	else if (AssetName.Contains(TEXT("Medieval")) || AssetName.Contains(TEXT("Castle")) || 
			 AssetName.Contains(TEXT("Ancient")))
	{
		Semantic.Theme = TEXT("Medieval");
	}
	else if (AssetName.Contains(TEXT("SciFi")) || AssetName.Contains(TEXT("Tech")) || 
			 AssetName.Contains(TEXT("Future")))
	{
		Semantic.Theme = TEXT("SciFi");
	}
	
	// Calculate human scale reference
	float AvgDimension = (AssetData->BoxExtent.X + AssetData->BoxExtent.Y + AssetData->BoxExtent.Z) / 3.0f;
	Semantic.HumanScaleReference = AvgDimension / 90.0f; // Average human half-height is ~90cm
	
	// Visual style analysis
	FSceneGenieVisualProperties& Visual = AssetData->VisualProperties;
	
	// Determine visual style based on various factors
	if (AssetPath.Contains(TEXT("Realistic")) || AssetName.Contains(TEXT("Photorealistic")))
	{
		Visual.VisualStyle = ESceneGenieVisualStyle::Realistic;
	}
	else if (AssetPath.Contains(TEXT("Stylized")) || AssetName.Contains(TEXT("Cartoon")))
	{
		Visual.VisualStyle = ESceneGenieVisualStyle::Stylized;
	}
	else if (AssetPath.Contains(TEXT("LowPoly")) || AssetName.Contains(TEXT("Simple")))
	{
		Visual.VisualStyle = ESceneGenieVisualStyle::LowPoly;
	}
	
	// Set performance metrics based on asset type
	FSceneGeniePerformanceMetrics& PerfMetrics = AssetData->PerformanceMetrics;
	
	// These would be properly calculated from actual mesh data in ProcessAsset
	// For now, we'll estimate based on type
	if (AssetData->AssetType == ESceneGenieAssetType::StaticMesh)
	{
		if (FSceneGenieStaticMeshData* MeshData = static_cast<FSceneGenieStaticMeshData*>(AssetData.Get()))
		{
			PerfMetrics.TriangleCount = MeshData->NumTriangles;
			PerfMetrics.LODCount = MeshData->NumLODs;
			
			// Estimate other metrics
			PerfMetrics.VertexCount = PerfMetrics.TriangleCount * 3 / 2; // Rough estimate
			PerfMetrics.DrawCalls = MeshData->MaterialSlots.Num();
		}
	}
	
	// Generate usage hint
	FString UsageHint = FString::Printf(
		TEXT("Best used for %s environments. Scale: %.1fx human size."),
		Semantic.UsageContext == ESceneGenieUsageContext::Indoor ? TEXT("indoor") : TEXT("outdoor"),
		Semantic.HumanScaleReference
	);
	
	if (Semantic.Tags.Num() > 0)
	{
		UsageHint += TEXT(" Tags: ");
		UsageHint += FString::Join(Semantic.Tags, TEXT(", "));
	}
	
	Semantic.UsageHint = UsageHint;
}

bool SSceneGeniePanel::IsActorVisibleInViewport(AActor* Actor, FLevelEditorViewportClient* ViewportClient) const
{
	if (!Actor || !ViewportClient) return false;

	// Get actor bounds
	FBox ActorBounds = Actor->GetComponentsBoundingBox();
	if (!ActorBounds.IsValid) return false;

	// Get viewport view matrix
	FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
		ViewportClient->Viewport,
		ViewportClient->GetScene(),
		ViewportClient->EngineShowFlags)
		.SetRealtimeUpdate(ViewportClient->IsRealtime()));

	FSceneView* View = ViewportClient->CalcSceneView(&ViewFamily);
	if (!View) return false;

	// Check if bounds are in view frustum
	bool bIsVisible = View->ViewFrustum.IntersectBox(ActorBounds.GetCenter(), ActorBounds.GetExtent());

	// Additional check: is actor behind camera?
	FVector CameraLocation = ViewportClient->GetViewLocation();
	FVector CameraDirection = ViewportClient->GetViewRotation().Vector();
	FVector ToActor = ActorBounds.GetCenter() - CameraLocation;
	
	if (FVector::DotProduct(ToActor.GetSafeNormal(), CameraDirection) < 0.0f)
	{
		bIsVisible = false;
	}

	return bIsVisible;
}

FString SSceneGeniePanel::CaptureViewportScreenshot(FLevelEditorViewportClient* ViewportClient, TArray<FString>& OutVisibleSelectedActors, TMap<FString, FVector2D>& OutScreenPositions) const
{
	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Starting capture process"));
	
	if (!ViewportClient)
	{
		UE_LOG(LogTemp, Warning, TEXT("CaptureViewportScreenshot: ViewportClient is null"));
		return TEXT("");
	}
	
	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: ViewportClient is valid"));
	
	if (!ViewportClient->Viewport)
	{
		UE_LOG(LogTemp, Warning, TEXT("CaptureViewportScreenshot: ViewportClient->Viewport is null"));
		return TEXT("");
	}

	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Viewport is valid"));

	// Get viewport size
	FIntPoint ViewportSize = ViewportClient->Viewport->GetSizeXY();
	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Viewport size %dx%d"), ViewportSize.X, ViewportSize.Y);
	
	if (ViewportSize.X <= 0 || ViewportSize.Y <= 0) 
	{
		UE_LOG(LogTemp, Warning, TEXT("CaptureViewportScreenshot: Invalid viewport size %dx%d"), ViewportSize.X, ViewportSize.Y);
		
		// Try to force a redraw and check again
		if (ViewportClient->Viewport->GetViewportWidget().IsValid())
		{
			UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Trying to invalidate viewport"));
			ViewportClient->Viewport->InvalidateDisplay();
			ViewportClient->RedrawRequested(ViewportClient->Viewport);
			
			// Check size again
			ViewportSize = ViewportClient->Viewport->GetSizeXY();
			UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Viewport size after redraw: %dx%d"), ViewportSize.X, ViewportSize.Y);
		}
		
		if (ViewportSize.X <= 0 || ViewportSize.Y <= 0)
		{
			return TEXT("");
		}
	}

	// Read the viewport pixels
	TArray<FColor> Bitmap;
	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Attempting to read %d pixels"), ViewportSize.X * ViewportSize.Y);
	
	if (!ViewportClient->Viewport->ReadPixels(Bitmap, FReadSurfaceDataFlags(), FIntRect(0, 0, ViewportSize.X, ViewportSize.Y)))
	{
		UE_LOG(LogTemp, Warning, TEXT("CaptureViewportScreenshot: Failed to read viewport pixels"));
		return TEXT("");
	}
	
	UE_LOG(LogTemp, Log, TEXT("CaptureViewportScreenshot: Successfully read %d pixels"), Bitmap.Num());

	// Create a 256x256 resized version (reduced for token efficiency)
	const int32 TargetSize = 256;
	TArray<FColor> ResizedBitmap;
	ResizedBitmap.SetNum(TargetSize * TargetSize);

	// Simple bilinear resize
	float XScale = (float)ViewportSize.X / TargetSize;
	float YScale = (float)ViewportSize.Y / TargetSize;

	for (int32 Y = 0; Y < TargetSize; Y++)
	{
		for (int32 X = 0; X < TargetSize; X++)
		{
			// Find source pixel
			int32 SrcX = FMath::Clamp((int32)(X * XScale), 0, ViewportSize.X - 1);
			int32 SrcY = FMath::Clamp((int32)(Y * YScale), 0, ViewportSize.Y - 1);
			
			ResizedBitmap[Y * TargetSize + X] = Bitmap[SrcY * ViewportSize.X + SrcX];
		}
	}

	// Check selected actors visibility and calculate screen positions
	if (GEditor)
	{
		USelection* Selection = GEditor->GetSelectedActors();
		if (Selection)
		{
			for (FSelectionIterator It(*Selection); It; ++It)
			{
				AActor* Actor = Cast<AActor>(*It);
				if (Actor && IsActorVisibleInViewport(Actor, ViewportClient))
				{
					FString ActorName = Actor->GetActorLabel();
					OutVisibleSelectedActors.Add(ActorName);

					// Calculate screen position
					FVector ActorLocation = Actor->GetActorLocation();
					FVector2D ScreenPos;
					
					FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
						ViewportClient->Viewport,
						ViewportClient->GetScene(),
						ViewportClient->EngineShowFlags)
						.SetRealtimeUpdate(ViewportClient->IsRealtime()));

					FSceneView* View = ViewportClient->CalcSceneView(&ViewFamily);
					if (View && View->ScreenToPixel(View->WorldToScreen(ActorLocation), ScreenPos))
					{
						// Normalize to 0-1 range for 256x256 image
						ScreenPos.X = ScreenPos.X / ViewportSize.X;
						ScreenPos.Y = ScreenPos.Y / ViewportSize.Y;
						OutScreenPositions.Add(ActorName, ScreenPos);
					}
				}
			}
		}
	}

	// Convert to PNG
	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	
	if (!ImageWrapper.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to create image wrapper"));
		return TEXT("");
	}

	// Set the raw data
	ImageWrapper->SetRaw(ResizedBitmap.GetData(), ResizedBitmap.Num() * sizeof(FColor), TargetSize, TargetSize, ERGBFormat::BGRA, 8);
	
	// Compress to PNG
	const TArray64<uint8>& CompressedData = ImageWrapper->GetCompressed();
	
	// Convert to base64
	// FBase64::Encode expects TArray<uint8>, not TArray64<uint8>, so we need to convert
	TArray<uint8> CompressedDataArray;
	CompressedDataArray.SetNum(CompressedData.Num());
	FMemory::Memcpy(CompressedDataArray.GetData(), CompressedData.GetData(), CompressedData.Num());
	FString Base64String = FBase64::Encode(CompressedDataArray);
	
	return Base64String;
}

TSharedRef<ITableRow> SSceneGeniePanel::OnGenerateTileForAssetList(TSharedPtr<FSceneGenieAssetData> InItem, const TSharedRef<STableViewBase>& OwnerTable)
{
	// More robust null check
	if (!InItem.IsValid() || !InItem.Get())
	{
		UE_LOG(LogTemp, Warning, TEXT("Invalid asset data in OnGenerateTileForAssetList"));
		return SNew(STableRow<TSharedPtr<FSceneGenieAssetData>>, OwnerTable)
		[
			SNew(SBox)
			.WidthOverride(90)
			.HeightOverride(110)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("InvalidAsset", "Invalid Asset"))
				.Justification(ETextJustify::Center)
			]
		];
	}

	// Use the new enhanced thumbnail widget with full drag-and-drop support
	TSharedRef<SSceneGenieAssetThumbnail> ThumbnailWidget = SNew(SSceneGenieAssetThumbnail)
		.AssetData(InItem->AssetData)
		.ThumbnailSize(80)
		.ThumbnailPool(ThumbnailPool)
		.ShowLabel(true)
		.ShowTooltip(true)
		.AllowDragDrop(true)
		.OnAssetDoubleClicked_Lambda([InItem]() {
			// Handle double-click to open asset
			if (InItem.IsValid() && InItem->AssetData.IsValid())
			{
				UE_LOG(LogTemp, Log, TEXT("Double-clicked asset: %s"), *InItem->AssetName);
			}
		})
		.OnThumbnailRendered_Lambda([InItem]() {
			// Handle thumbnail rendered event
			if (InItem.IsValid())
			{
				UE_LOG(LogTemp, VeryVerbose, TEXT("Thumbnail rendered for: %s"), *InItem->AssetName);
			}
		});

	// Create a table row with the enhanced thumbnail widget
	return SNew(STableRow<TSharedPtr<FSceneGenieAssetData>>, OwnerTable)
		.Padding(FMargin(2))
		.ShowSelection(true)
		[
			SNew(SBox)
			.WidthOverride(90)
			.HeightOverride(130)
			[
				ThumbnailWidget
			]
		];
}

TSharedPtr<FSlateBrush> SSceneGeniePanel::CreateBrushFromBase64(const FString& Base64Data) const
{
	if (Base64Data.IsEmpty())
	{
		UE_LOG(LogTemp, VeryVerbose, TEXT("CreateBrushFromBase64: Empty Base64 data"));
		return nullptr;
	}

	// Decode Base64 to binary data
	TArray<uint8> BinaryData;
	if (!FBase64::Decode(Base64Data, BinaryData) || BinaryData.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to decode Base64 thumbnail data"));
		return nullptr;
	}

	// Create texture from binary data using transient package to prevent GC
	UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage(), NAME_None, RF_Transient);
	if (!Texture)
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to create texture object"));
		return nullptr;
	}

	// Try to import the image data using ImageWrapper
	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	
	if (!ImageWrapper.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to create image wrapper"));
		return nullptr;
	}

	if (!ImageWrapper->SetCompressed(BinaryData.GetData(), BinaryData.Num()))
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to set compressed image data (size: %d)"), BinaryData.Num());
		return nullptr;
	}

	// Get the raw image data
	TArray64<uint8> RawData;
	if (!ImageWrapper->GetRaw(ERGBFormat::BGRA, 8, RawData) || RawData.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to get raw image data"));
		return nullptr;
	}

	// Set up texture properties
	int32 Width = ImageWrapper->GetWidth();
	int32 Height = ImageWrapper->GetHeight();
	
	if (Width <= 0 || Height <= 0 || Width > 2048 || Height > 2048)
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Invalid image dimensions: %dx%d"), Width, Height);
		return nullptr;
	}

	// Initialize texture with proper settings
	Texture->SetPlatformData(new FTexturePlatformData());
	Texture->GetPlatformData()->SizeX = Width;
	Texture->GetPlatformData()->SizeY = Height;
	Texture->GetPlatformData()->SetNumSlices(1);
	Texture->GetPlatformData()->PixelFormat = PF_B8G8R8A8;

	// Proper texture settings for UI
	Texture->SRGB = true;
	Texture->CompressionSettings = TextureCompressionSettings::TC_EditorIcon;
	Texture->MipGenSettings = TextureMipGenSettings::TMGS_NoMipmaps;
	Texture->LODGroup = TextureGroup::TEXTUREGROUP_UI;
	Texture->Filter = TextureFilter::TF_Bilinear; // Use bilinear filtering for smoother appearance

	// Create mip
	FTexture2DMipMap* Mip = new FTexture2DMipMap();
	Texture->GetPlatformData()->Mips.Add(Mip);
	Mip->SizeX = Width;
	Mip->SizeY = Height;

	// Copy the image data safely
	Mip->BulkData.Lock(LOCK_READ_WRITE);
	void* TextureData = Mip->BulkData.Realloc(RawData.Num());
	if (TextureData && RawData.Num() > 0)
	{
		FMemory::Memcpy(TextureData, RawData.GetData(), RawData.Num());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("CreateBrushFromBase64: Failed to allocate texture data"));
		Mip->BulkData.Unlock();
		return nullptr;
	}
	Mip->BulkData.Unlock();

	// Update texture resource on render thread
	Texture->UpdateResource();

	// Add to root to prevent garbage collection
	Texture->AddToRoot();

	// Track rooted texture for cleanup
	RootedTextures.Add(Texture);

	// Create brush from texture - use exact display size
	TSharedPtr<FSlateBrush> NewBrush = MakeShareable(new FSlateImageBrush(
		Texture, 
		FVector2D(64, 64), // Display size in UI
		FLinearColor::White,
		ESlateBrushTileType::NoTile,
		ESlateBrushImageType::FullColor
	));
	
	// Set the drawing method to ensure proper rendering
	if (NewBrush.IsValid())
	{
		NewBrush->DrawAs = ESlateBrushDrawType::Image;
	}
	
	UE_LOG(LogTemp, VeryVerbose, TEXT("CreateBrushFromBase64: Successfully created brush %dx%d"), Width, Height);
	return NewBrush;
}

const FSlateBrush* SSceneGeniePanel::GetFallbackBrushForAssetType(ESceneGenieAssetType AssetType) const
{
	// Return appropriate fallback brushes based on asset type
	switch (AssetType)
	{
		case ESceneGenieAssetType::StaticMesh:
			return FAppStyle::GetBrush("ClassIcon.StaticMeshComponent");
		case ESceneGenieAssetType::SkeletalMesh:
			return FAppStyle::GetBrush("ClassIcon.SkeletalMeshComponent");
		case ESceneGenieAssetType::Texture:
			return FAppStyle::GetBrush("ClassIcon.Texture2D");
		case ESceneGenieAssetType::Material:
			return FAppStyle::GetBrush("ClassIcon.Material");
		case ESceneGenieAssetType::Blueprint:
			return FAppStyle::GetBrush("ClassIcon.Blueprint");
		case ESceneGenieAssetType::Animation:
			return FAppStyle::GetBrush("ClassIcon.AnimSequence");
		case ESceneGenieAssetType::ParticleSystem:
			return FAppStyle::GetBrush("ClassIcon.ParticleSystem");
		case ESceneGenieAssetType::Niagara:
			return FAppStyle::GetBrush("ClassIcon.NiagaraSystem");
		case ESceneGenieAssetType::SoundCue:
			return FAppStyle::GetBrush("ClassIcon.SoundCue");
		case ESceneGenieAssetType::LevelSequence:
			return FAppStyle::GetBrush("ClassIcon.LevelSequence");
		case ESceneGenieAssetType::Landscape:
			return FAppStyle::GetBrush("ClassIcon.Landscape");
		default:
			return FAppStyle::GetBrush("ClassIcon.Default");
	}
}

SSceneGeniePanel::~SSceneGeniePanel()
{
	CleanupThumbnailCache();
}

void SSceneGeniePanel::CleanupThumbnailCache()
{
	// Clear the brush cache
	ThumbnailBrushCache.Empty();

	// Clear native thumbnail cache
	NativeThumbnailCache.Empty();

	// Remove all rooted textures from root to allow garbage collection
	for (UTexture2D* Texture : RootedTextures)
	{
		if (IsValid(Texture))
		{
			Texture->RemoveFromRoot();
		}
	}
	RootedTextures.Empty();
}

#undef LOCTEXT_NAMESPACE