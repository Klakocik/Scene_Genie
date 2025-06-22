// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Input/Reply.h"
#include "Widgets/Views/SListView.h"
#include "SceneGenieData.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/SWindow.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Base64.h"

class SSceneGeniePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSceneGeniePanel) {}
	SLATE_END_ARGS()

	/** Constructs this widget with InArgs */
	void Construct(const FArguments& InArgs);

private:
	/** Handler for when a drag operation enters the drop zone */
	virtual void OnDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;

	/** Handler for when a drag operation leaves the drop zone */
	virtual void OnDragLeave(const FDragDropEvent& DragDropEvent) override;

	/** Handler for when a drag operation is dropped on the drop zone */
	virtual FReply OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;

	/** Gets the brush for the drop zone border, changes when dragging over */
	const FSlateBrush* GetDropZoneBorderBrush() const;

	/** Handler for generating a row in the asset list view */
	TSharedRef<ITableRow> OnGenerateRowForAssetList(TSharedPtr<FSceneGenieAssetData> InItem, const TSharedRef<STableViewBase>& OwnerTable);

	/** Handler for generating a widget in the LLM selector */
	TSharedRef<SWidget> OnGenerateWidgetForLLMSelector(TSharedPtr<FString> InItem);

	/** Handler for LLM selection changed */
	void OnLLMSelectionChanged(TSharedPtr<FString> NewSelection, ESelectInfo::Type SelectInfo);

	/** Handler for send button clicked */
	FReply OnSendClicked();

	/** Handler for settings button clicked */
	FReply OnSettingsClicked();

	/** Helper method for using local API as fallback */
	FReply UseLocalApi();

	/** Handler for prompt text changed */
	void OnPromptTextChanged(const FText& InText);

	/** Function to clear all currently processed assets */
	FReply ClearAssets();

	/** Flag to indicate if a drag operation is currently over the drop zone */
	bool bIsDragOver = false;

	/** The container for the asset data */
	TArray<TSharedPtr<FSceneGenieAssetData>> DroppedAssets;

	/** The container for LLM options */
	TArray<TSharedPtr<FString>> LLMOptions;

	/** The user prompt text */
	FString UserPrompt;

	/** The selected LLM */
	TSharedPtr<FString> SelectedLLM;

	/** The list view widget */
	TSharedPtr<SListView<TSharedPtr<FSceneGenieAssetData>>> AssetListView;

	/** The conversation scroll box */
	TSharedPtr<SScrollBox> ConversationScrollBox;

	/** The prompt input box */
	TSharedPtr<SMultiLineEditableTextBox> PromptInputBox;

	/** The LLM selector */
	TSharedPtr<SComboBox<TSharedPtr<FString>>> LLMSelector;

	/** Function to get the text of the selected LLM */
	FText GetSelectedLLMText() const;

	/** Function to get provider name from enum */
	FString GetProviderName(ELLMProvider Provider) const;

	/** Gather enhanced scene context (viewport camera, selected actor, and scene analysis) */
	FSceneGenieContext GatherSceneContext() const;

	/** Gather scene composition data */
	FSceneGenieComposition GatherSceneComposition(UWorld* World) const;

	/** Gather environment information */
	FSceneGenieEnvironment GatherEnvironmentInfo(UWorld* World) const;

	/** Gather lighting information */
	FSceneGenieLighting GatherLightingInfo(UWorld* World) const;

	/** Gather performance state */
	FSceneGeniePerformanceState GatherPerformanceState(UWorld* World) const;

	/** Capture viewport screenshot and encode to base64 */
	FString CaptureViewportScreenshot(class FLevelEditorViewportClient* ViewportClient, TArray<FString>& OutVisibleSelectedActors, TMap<FString, FVector2D>& OutScreenPositions) const;

	/** Check if actor is visible in viewport */
	bool IsActorVisibleInViewport(class AActor* Actor, class FLevelEditorViewportClient* ViewportClient) const;

	/** Analyze asset for enhanced properties */
	void AnalyzeAssetProperties(TSharedPtr<FSceneGenieAssetData> AssetData) const;

	/** List of asset IDs placed in this session */
	mutable TArray<FString> PlacedAssetIds;
	
	/** Map of placed actors in this session for action execution */
	TMap<FString, AActor*> PlacedActorsMap;
};