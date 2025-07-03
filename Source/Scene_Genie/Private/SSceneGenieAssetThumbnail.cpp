// Copyright Epic Games, Inc. All Rights Reserved.

#include "SSceneGenieAssetThumbnail.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Styling/AppStyle.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Widgets/Input/SButton.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Engine/Blueprint.h"
#include "Animation/AnimSequence.h"
#include "Particles/ParticleSystem.h"
#include "NiagaraSystem.h"
#include "Sound/SoundCue.h"
#include "LevelSequence.h"
#include "Landscape.h"

#define LOCTEXT_NAMESPACE "SSceneGenieAssetThumbnail"

void SSceneGenieAssetThumbnail::Construct(const FArguments& InArgs)
{
	AssetData = InArgs._AssetData;
	ThumbnailSize = InArgs._ThumbnailSize;
	ThumbnailPool = InArgs._ThumbnailPool;
	bShowLabel = InArgs._ShowLabel;
	bShowTooltip = InArgs._ShowTooltip;
	bAllowDragDrop = InArgs._AllowDragDrop;
	HighlightedText = InArgs._HighlightedText;
	OnAssetDoubleClicked = InArgs._OnAssetDoubleClicked;
	OnThumbnailRendered = InArgs._OnThumbnailRendered;
	
	bIsMouseOver = false;
	bIsDragging = false;
	
	// Ensure we have a thumbnail pool
	if (!ThumbnailPool.IsValid())
	{
		ThumbnailPool = MakeShared<FAssetThumbnailPool>(64);
	}
	
	// Create the thumbnail
	AssetThumbnail = MakeShared<FAssetThumbnail>(AssetData, ThumbnailSize, ThumbnailSize, ThumbnailPool);
	
	// Register for thumbnail events
	if (ThumbnailPool.IsValid())
	{
		ThumbnailRenderedHandle = ThumbnailPool->OnThumbnailRendered().AddSP(this, &SSceneGenieAssetThumbnail::OnThumbnailRenderedInternal);
		ThumbnailRenderFailedHandle = ThumbnailPool->OnThumbnailRenderFailed().AddSP(this, &SSceneGenieAssetThumbnail::OnThumbnailRenderFailedInternal);
	}
	
	// Create the thumbnail widget
	ThumbnailWidget = CreateThumbnailWidget();
	
	// Build the widget layout - use SVerticalBox directly
	TSharedRef<SVerticalBox> MainContent = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(ThumbnailSize)
			.HeightOverride(ThumbnailSize)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("ContentBrowser.AssetTileItem.ThumbnailAreaBackground"))
				.BorderBackgroundColor_Lambda([this]() -> FLinearColor {
					if (bIsDragging)
					{
						return FLinearColor(0.1f, 0.1f, 0.1f, 0.8f);
					}
					else if (bIsMouseOver)
					{
						return FLinearColor(0.08f, 0.08f, 0.08f, 1.0f);
					}
					return FLinearColor(0.05f, 0.05f, 0.05f, 1.0f);
				})
				.Padding(2)
				[
					ThumbnailWidget.ToSharedRef()
				]
			]
		];
	
	// Add label if requested
	if (bShowLabel)
	{
		MainContent->AddSlot()
		.AutoHeight()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Top)
		.Padding(4, 2, 4, 2)
		[
			CreateLabelWidget()
		];
	}
	
	// Set up tooltip
	TAttribute<FText> TooltipText;
	if (bShowTooltip)
	{
		TooltipText = TAttribute<FText>(this, &SSceneGenieAssetThumbnail::GetTooltipText);
	}
	
	ChildSlot
	[
		SNew(SOverlay)
		.ToolTipText(TooltipText)
		
		+ SOverlay::Slot()
		[
			MainContent
		]
		
		// Selection highlight overlay
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ContentBrowser.AssetTileItem.BorderSelected"))
			.BorderBackgroundColor_Lambda([this]() -> FLinearColor {
				return bIsMouseOver ? FLinearColor(0.2f, 0.4f, 0.8f, 0.3f) : FLinearColor::Transparent;
			})
			.Visibility(EVisibility::HitTestInvisible)
		]
	];
}

TSharedRef<SWidget> SSceneGenieAssetThumbnail::CreateThumbnailWidget()
{
	if (!AssetThumbnail.IsValid())
	{
		return SNew(SImage)
			.Image(FAppStyle::GetBrush("ClassIcon.Default"))
			.ColorAndOpacity(FLinearColor::White);
	}
	
	// Configure thumbnail settings based on the guide
	FAssetThumbnailConfig Config;
	Config.bAllowFadeIn = true;
	Config.bAllowRealTimeOnHovered = true;
	Config.ThumbnailLabel = EThumbnailLabel::NoLabel;
	Config.AllowAssetSpecificThumbnailOverlay = TAttribute<bool>(false);
	Config.HighlightedText = HighlightedText;
	Config.BorderPadding = TAttribute<FMargin>(FMargin(0));
	
	return AssetThumbnail->MakeThumbnailWidget(Config);
}

TSharedRef<SWidget> SSceneGenieAssetThumbnail::CreateLabelWidget()
{
	return SNew(SVerticalBox)
		
		// Asset name
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		.VAlign(VAlign_Top)
		[
			SNew(SBox)
			.HeightOverride(36) // Height for ~2-3 lines
			[
				SNew(STextBlock)
				.Text(FText::FromName(AssetData.AssetName))
				.Font(FAppStyle::GetFontStyle("ContentBrowser.AssetTileViewNameFont"))
				.ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.95f, 1.0f))
				.Justification(ETextJustify::Center)
				.AutoWrapText(true)
				.WrapTextAt(ThumbnailSize - 8) // Account for padding
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.HighlightText(HighlightedText)
				.ShadowOffset(FVector2D(1, 1))
				.ShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.7f))
				.LineHeightPercentage(0.9f)
			]
		]
		
		// Asset type
		+ SVerticalBox::Slot()
		.AutoHeight()
		.VAlign(VAlign_Bottom)
		.Padding(0, 0, 0, 2)
		[
			SNew(STextBlock)
			.Text(this, &SSceneGenieAssetThumbnail::GetAssetTypeText)
			.Font(FAppStyle::GetFontStyle("ContentBrowser.AssetListViewClassFont"))
			.ColorAndOpacity(this, &SSceneGenieAssetThumbnail::GetAssetTypeColor)
			.Justification(ETextJustify::Center)
		];
}

FText SSceneGenieAssetThumbnail::GetTooltipText() const
{
	FText AssetTypeText = GetAssetTypeText();
	
	return FText::Format(
		LOCTEXT("AssetTooltipFormat", "{0}\nType: {1}\nPath: {2}"),
		FText::FromName(AssetData.AssetName),
		AssetTypeText,
		FText::FromName(AssetData.PackageName)
	);
}

FText SSceneGenieAssetThumbnail::GetAssetTypeText() const
{
	if (AssetData.AssetClassPath.IsValid())
	{
		if (AssetData.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("StaticMeshType", "Static Mesh");
		}
		else if (AssetData.AssetClassPath == USkeletalMesh::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("SkeletalMeshType", "Skeletal Mesh");
		}
		else if (AssetData.AssetClassPath == UTexture2D::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("TextureType", "Texture");
		}
		else if (AssetData.AssetClassPath == UMaterial::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("MaterialType", "Material");
		}
		else if (AssetData.AssetClassPath == UBlueprint::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("BlueprintType", "Blueprint");
		}
		else if (AssetData.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("AnimationType", "Animation");
		}
		else if (AssetData.AssetClassPath == UParticleSystem::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("ParticleType", "Particle System");
		}
		else if (AssetData.AssetClassPath == UNiagaraSystem::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("NiagaraType", "Niagara System");
		}
		else if (AssetData.AssetClassPath == USoundCue::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("SoundType", "Sound Cue");
		}
		else if (AssetData.AssetClassPath == ULevelSequence::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("SequenceType", "Level Sequence");
		}
		else if (AssetData.AssetClassPath == ALandscape::StaticClass()->GetClassPathName())
		{
			return LOCTEXT("LandscapeType", "Landscape");
		}
	}
	
	return LOCTEXT("UnknownType", "Unknown");
}

FSlateColor SSceneGenieAssetThumbnail::GetAssetTypeColor() const
{
	// Return different colors based on asset type for better visual categorization
	if (AssetData.AssetClassPath.IsValid())
	{
		if (AssetData.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName() ||
			AssetData.AssetClassPath == USkeletalMesh::StaticClass()->GetClassPathName())
		{
			return FSlateColor(FLinearColor(0.2f, 0.7f, 0.2f, 1.0f)); // Green for meshes
		}
		else if (AssetData.AssetClassPath == UTexture2D::StaticClass()->GetClassPathName())
		{
			return FSlateColor(FLinearColor(0.7f, 0.2f, 0.7f, 1.0f)); // Magenta for textures
		}
		else if (AssetData.AssetClassPath == UMaterial::StaticClass()->GetClassPathName())
		{
			return FSlateColor(FLinearColor(0.2f, 0.2f, 0.7f, 1.0f)); // Blue for materials
		}
		else if (AssetData.AssetClassPath == UBlueprint::StaticClass()->GetClassPathName())
		{
			return FSlateColor(FLinearColor(0.2f, 0.6f, 0.8f, 1.0f)); // Light blue for blueprints
		}
		else if (AssetData.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
		{
			return FSlateColor(FLinearColor(0.8f, 0.6f, 0.2f, 1.0f)); // Orange for animations
		}
	}
	
	return FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f)); // Gray for unknown
}

void SSceneGenieAssetThumbnail::RefreshThumbnail()
{
	if (AssetThumbnail.IsValid())
	{
		AssetThumbnail->RefreshThumbnail();
	}
}

void SSceneGenieAssetThumbnail::SetRealTimeRendering(bool bRealTime)
{
	if (AssetThumbnail.IsValid())
	{
		AssetThumbnail->SetRealTime(bRealTime);
	}
}

FReply SSceneGenieAssetThumbnail::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bAllowDragDrop && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		return FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
	}
	
	return FReply::Unhandled();
}

FReply SSceneGenieAssetThumbnail::OnMouseButtonDoubleClick(const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		// Execute double-click callback
		OnAssetDoubleClicked.ExecuteIfBound();
		
		// Open asset in editor
		if (AssetData.IsValid())
		{
			FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
			IContentBrowserSingleton& ContentBrowser = ContentBrowserModule.Get();
			
			TArray<FAssetData> AssetsToOpen;
			AssetsToOpen.Add(AssetData);
			ContentBrowser.SyncBrowserToAssets(AssetsToOpen);
		}
		
		return FReply::Handled();
	}
	
	return FReply::Unhandled();
}

FReply SSceneGenieAssetThumbnail::OnDragDetected(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bAllowDragDrop && AssetData.IsValid())
	{
		bIsDragging = true;
		
		// Create drag drop operation
		TSharedRef<FAssetDragDropOp> DragDropOp = FAssetDragDropOp::New(TArray<FAssetData>{AssetData});
		
		// Note: SetAssetThumbnail method doesn't exist in UE5.6
		// Drag and drop will work without thumbnail preview
		
		return FReply::Handled().BeginDragDrop(DragDropOp);
	}
	
	return FReply::Unhandled();
}

void SSceneGenieAssetThumbnail::OnDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	// Handle drag enter if needed
}

void SSceneGenieAssetThumbnail::OnDragLeave(const FDragDropEvent& DragDropEvent)
{
	// Handle drag leave if needed
}

FReply SSceneGenieAssetThumbnail::OnDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	return FReply::Unhandled();
}

FReply SSceneGenieAssetThumbnail::OnDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent)
{
	return FReply::Unhandled();
}

void SSceneGenieAssetThumbnail::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	bIsMouseOver = true;
	
	// Enable real-time rendering on hover for materials and other animated assets
	if (AssetThumbnail.IsValid())
	{
		if (AssetData.AssetClassPath == UMaterial::StaticClass()->GetClassPathName())
		{
			AssetThumbnail->SetRealTime(true);
		}
	}
}

void SSceneGenieAssetThumbnail::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	bIsMouseOver = false;
	bIsDragging = false;
	
	// Disable real-time rendering when not hovering
	if (AssetThumbnail.IsValid())
	{
		AssetThumbnail->SetRealTime(false);
	}
}

void SSceneGenieAssetThumbnail::OnThumbnailRenderedInternal(const FAssetData& RenderedAssetData)
{
	if (RenderedAssetData.PackageName == AssetData.PackageName)
	{
		// Execute callback
		OnThumbnailRendered.ExecuteIfBound();
	}
}

void SSceneGenieAssetThumbnail::OnThumbnailRenderFailedInternal(const FAssetData& FailedAssetData)
{
	if (FailedAssetData.PackageName == AssetData.PackageName)
	{
		UE_LOG(LogTemp, Warning, TEXT("Thumbnail render failed for asset: %s"), *AssetData.AssetName.ToString());
	}
}

#undef LOCTEXT_NAMESPACE 