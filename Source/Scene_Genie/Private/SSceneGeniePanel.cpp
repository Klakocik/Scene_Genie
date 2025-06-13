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
								+ SHeaderRow::Column("AssetName").DefaultLabel(LOCTEXT("AssetNameHeader", "Asset Name")).FillWidth(0.7f)
								+ SHeaderRow::Column("AssetClass").DefaultLabel(LOCTEXT("AssetClassHeader", "Class")).FillWidth(0.3f)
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
					.Padding(5, 0, 0, 0)
					[
						SNew(SButton)
						.OnClicked(this, &SSceneGeniePanel::OnSendClicked)
						.Text(LOCTEXT("SendButton", "Send"))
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
			UObject* AssetObject = Asset.GetAsset();
			if (AssetObject)
			{
				TSharedPtr<FSceneGenieAssetData> NewAssetData = MakeShareable(new FSceneGenieAssetData());
				NewAssetData->AssetName = AssetObject->GetName();
				NewAssetData->AssetPath = AssetObject->GetPathName();
				NewAssetData->AssetClass = AssetObject->GetClass();
				
				if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(AssetObject))
				{
					NewAssetData->BoxExtent = StaticMesh->GetBoundingBox().GetExtent();
				}

				DroppedAssets.Add(NewAssetData);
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
	return SNew(STableRow<TSharedPtr<FSceneGenieAssetData>>, OwnerTable)
		.Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(0.7f)
			.Padding(0, 0, 5, 0)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(InItem->AssetName))
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.3f)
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

FText SSceneGeniePanel::GetSelectedLLMText() const
{
	if (SelectedLLM.IsValid())
	{
		return FText::FromString(*SelectedLLM);
	}
	return LOCTEXT("NoLLMSelected", "Select LLM");
}

FReply SSceneGeniePanel::OnSendClicked()
{
	if (PromptInputBox.IsValid() && !PromptInputBox->GetText().IsEmpty())
	{
		const FText PromptText = PromptInputBox->GetText();
		const FString LLMName = SelectedLLM.IsValid() ? *SelectedLLM : TEXT("None");
		
		ConversationScrollBox->AddSlot()
		[
			SNew(STextBlock)
			.Text(FText::Format(LOCTEXT("UserPromptFormat", "You: {0}"), PromptText))
			.AutoWrapText(true)
		];

		UE_LOG(LogTemp, Log, TEXT("Sending prompt to %s: %s"), *LLMName, *PromptText.ToString());

		PromptInputBox->SetText(FText());

		// Placeholder for LLM response
		ConversationScrollBox->AddSlot()
		[
			SNew(STextBlock)
			.Text(FText::Format(LOCTEXT("LLMResponseFormat", "{0}: Thinking..."), FText::FromString(LLMName)))
			.AutoWrapText(true)
			.ColorAndOpacity(FSlateColor(FLinearColor::Yellow))
		];

		ConversationScrollBox->ScrollToEnd();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE