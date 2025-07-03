// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "AssetThumbnail.h"
#include "AssetRegistry/AssetData.h"
#include "SceneGenieData.h"
#include "Input/Reply.h"
#include "Input/DragAndDrop.h"

/**
 * Enhanced thumbnail widget for Scene Genie assets with full drag-and-drop support
 * Based on UE5.6 thumbnail system implementation guide
 */
class SSceneGenieAssetThumbnail : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSceneGenieAssetThumbnail)
		: _AssetData()
		, _ThumbnailSize(128)
		, _ThumbnailPool(nullptr)
		, _ShowLabel(true)
		, _ShowTooltip(true)
		, _AllowDragDrop(true)
		, _HighlightedText()
		{}
		
		/** The asset data to display */
		SLATE_ARGUMENT(FAssetData, AssetData)
		
		/** Size of the thumbnail */
		SLATE_ARGUMENT(uint32, ThumbnailSize)
		
		/** Thumbnail pool to use for rendering */
		SLATE_ARGUMENT(TSharedPtr<FAssetThumbnailPool>, ThumbnailPool)
		
		/** Whether to show the asset name label */
		SLATE_ARGUMENT(bool, ShowLabel)
		
		/** Whether to show detailed tooltip */
		SLATE_ARGUMENT(bool, ShowTooltip)
		
		/** Whether to allow drag and drop */
		SLATE_ARGUMENT(bool, AllowDragDrop)
		
		/** Text to highlight in the label */
		SLATE_ARGUMENT(FText, HighlightedText)
		
		/** Callback when asset is double-clicked */
		SLATE_EVENT(FSimpleDelegate, OnAssetDoubleClicked)
		
		/** Callback when thumbnail is rendered */
		SLATE_EVENT(FSimpleDelegate, OnThumbnailRendered)
		
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Get the asset data */
	const FAssetData& GetAssetData() const { return AssetData; }
	
	/** Get the thumbnail */
	TSharedPtr<FAssetThumbnail> GetThumbnail() const { return AssetThumbnail; }
	
	/** Refresh the thumbnail */
	void RefreshThumbnail();
	
	/** Set real-time rendering */
	void SetRealTimeRendering(bool bRealTime);

	// SWidget interface
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply OnDragDetected(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;
	virtual void OnDragLeave(const FDragDropEvent& DragDropEvent) override;
	virtual FReply OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;
	virtual FReply OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	/** Create the thumbnail widget */
	TSharedRef<SWidget> CreateThumbnailWidget();
	
	/** Create the label widget */
	TSharedRef<SWidget> CreateLabelWidget();
	
	/** Get the tooltip text */
	FText GetTooltipText() const;
	
	/** Get the asset type text */
	FText GetAssetTypeText() const;
	
	/** Get the color for the asset type */
	FSlateColor GetAssetTypeColor() const;
	
	/** Handle thumbnail rendered event */
	void OnThumbnailRenderedInternal(const FAssetData& RenderedAssetData);
	
	/** Handle thumbnail render failed event */
	void OnThumbnailRenderFailedInternal(const FAssetData& FailedAssetData);

private:
	/** The asset data */
	FAssetData AssetData;
	
	/** Thumbnail size */
	uint32 ThumbnailSize;
	
	/** Thumbnail pool */
	TSharedPtr<FAssetThumbnailPool> ThumbnailPool;
	
	/** The thumbnail object */
	TSharedPtr<FAssetThumbnail> AssetThumbnail;
	
	/** The thumbnail widget */
	TSharedPtr<SWidget> ThumbnailWidget;
	
	/** Configuration options */
	bool bShowLabel;
	bool bShowTooltip;
	bool bAllowDragDrop;
	FText HighlightedText;
	
	/** Event callbacks */
	FSimpleDelegate OnAssetDoubleClicked;
	FSimpleDelegate OnThumbnailRendered;
	
	/** Event handles */
	FDelegateHandle ThumbnailRenderedHandle;
	FDelegateHandle ThumbnailRenderFailedHandle;
	
	/** State tracking */
	bool bIsMouseOver;
	bool bIsDragging;
}; 