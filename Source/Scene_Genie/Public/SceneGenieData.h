// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "SceneGenieData.generated.h"

USTRUCT(BlueprintType)
struct FSceneGenieAssetData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FString AssetName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FString AssetPath;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	UClass* AssetClass = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FVector BoxExtent = FVector::ZeroVector;
};