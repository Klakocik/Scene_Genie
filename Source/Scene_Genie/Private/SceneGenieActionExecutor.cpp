#include "SceneGenieActionExecutor.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/SpotLight.h"
#include "Engine/DirectionalLight.h"
#include "Engine/RectLight.h"
#include "Engine/SkyLight.h"
#include "GameFramework/Actor.h"
#include "UObject/ConstructorHelpers.h"
#include "Editor.h"
#include "LevelEditor.h"
#include "Selection.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/SkeletalMeshActor.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Json.h"
#include "JsonObjectConverter.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/Blueprint.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Misc/MessageDialog.h"

bool USceneGenieActionExecutor::ExecuteAction(
    const FSceneGenieAction& Action,
    UWorld* World,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& AvailableAssets,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    if (!World)
    {
        OutMessage = TEXT("Invalid world context");
        return false;
    }

    FString ActionLower = Action.ActionName.ToLower();
    
    if (ActionLower == TEXT("place_asset"))
    {
        return ExecutePlaceAsset(Action, World, AvailableAssets, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("rotate_asset"))
    {
        return ExecuteRotateAsset(Action, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("set_scale"))
    {
        return ExecuteSetScale(Action, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("group_assets"))
    {
        return ExecuteGroupAssets(Action, World, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("add_lighting"))
    {
        return ExecuteAddLighting(Action, World, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("apply_material"))
    {
        return ExecuteApplyMaterial(Action, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("align_to_surface"))
    {
        return ExecuteAlignToSurface(Action, World, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("distribute_in_bounds"))
    {
        return ExecuteDistributeInBounds(Action, World, AvailableAssets, PlacedActors, OutMessage);
    }
    else if (ActionLower == TEXT("delete_asset"))
    {
        return ExecuteDeleteAsset(Action, PlacedActors, OutMessage);
    }
    else
    {
        OutMessage = FString::Printf(TEXT("Unknown action: %s"), *Action.ActionName);
        return false;
    }
}

void USceneGenieActionExecutor::ExecuteActions(
    const TArray<FSceneGenieAction>& Actions,
    UWorld* World,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& AvailableAssets,
    TMap<FString, AActor*>& PlacedActors,
    FOnActionExecutionUpdate OnUpdate,
    FOnActionExecutionComplete OnComplete)
{
    if (!World)
    {
        OnComplete.ExecuteIfBound(false, TEXT("Invalid world context"));
        return;
    }

    int32 SuccessCount = 0;
    int32 FailCount = 0;
    FString LastError;

    for (const FSceneGenieAction& Action : Actions)
    {
        FString Message;
        bool bSuccess = ExecuteAction(Action, World, AvailableAssets, PlacedActors, Message);
        
        if (bSuccess)
        {
            SuccessCount++;
            OnUpdate.ExecuteIfBound(Message);
        }
        else
        {
            FailCount++;
            LastError = Message;
            OnUpdate.ExecuteIfBound(FString::Printf(TEXT("❌ Failed: %s"), *Message));
        }
    }

    FString CompleteMessage = FString::Printf(
        TEXT("Executed %d actions successfully, %d failed.%s"),
        SuccessCount,
        FailCount,
        FailCount > 0 ? *FString::Printf(TEXT(" Last error: %s"), *LastError) : TEXT("")
    );

    OnComplete.ExecuteIfBound(SuccessCount > 0, CompleteMessage);
}

bool USceneGenieActionExecutor::ExecutePlaceAsset(
    const FSceneGenieAction& Action,
    UWorld* World,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& AvailableAssets,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    // Get parameters
    FString AssetPath = Action.Parameters.FindRef(TEXT("asset_path"));
    FString LocationStr = Action.Parameters.FindRef(TEXT("location"));
    FString RotationStr = Action.Parameters.FindRef(TEXT("rotation"));
    FString ScaleStr = Action.Parameters.FindRef(TEXT("scale"));

    if (AssetPath.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_path parameter");
        return false;
    }

    // Parse location
    FVector Location = ParseVector(LocationStr);
    FRotator Rotation = RotationStr.IsEmpty() ? FRotator::ZeroRotator : ParseRotator(RotationStr);
    FVector Scale = ScaleStr.IsEmpty() ? FVector::OneVector : ParseVector(ScaleStr);

    // Load the asset
    FSoftObjectPath AssetPathObj(AssetPath);
    UObject* LoadedAsset = AssetPathObj.TryLoad();
    
    if (!LoadedAsset)
    {
        OutMessage = FString::Printf(TEXT("Failed to load asset: %s"), *AssetPath);
        return false;
    }

    AActor* SpawnedActor = nullptr;
    FString BaseAssetName = FPaths::GetBaseFilename(AssetPath);
    
    // Generate unique actor name by checking existing actors in the world
    FString UniqueActorName = BaseAssetName;
    int32 Counter = 1;
    
    // Check if an actor with this name already exists
    bool bNameExists = true;
    while (bNameExists)
    {
        bNameExists = false;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            AActor* ExistingActor = *It;
            if (ExistingActor && ExistingActor->GetActorLabel() == UniqueActorName)
            {
                // Name exists, try with number suffix
                UniqueActorName = FString::Printf(TEXT("%s%d"), *BaseAssetName, Counter);
                Counter++;
                bNameExists = true;
                break; // Exit this loop and start checking the new name
            }
        }
    }

    // Spawn based on asset type
    if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(LoadedAsset))
    {
        AStaticMeshActor* StaticMeshActor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
        if (StaticMeshActor)
        {
            StaticMeshActor->GetStaticMeshComponent()->SetStaticMesh(StaticMesh);
            StaticMeshActor->SetActorScale3D(Scale);
            StaticMeshActor->SetActorLabel(UniqueActorName);
            SpawnedActor = StaticMeshActor;
        }
    }
    else if (USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(LoadedAsset))
    {
        ASkeletalMeshActor* SkeletalMeshActor = World->SpawnActor<ASkeletalMeshActor>(Location, Rotation);
        if (SkeletalMeshActor)
        {
            SkeletalMeshActor->GetSkeletalMeshComponent()->SetSkeletalMesh(SkeletalMesh);
            SkeletalMeshActor->SetActorScale3D(Scale);
            SkeletalMeshActor->SetActorLabel(UniqueActorName);
            SpawnedActor = SkeletalMeshActor;
        }
    }
    else if (UBlueprint* Blueprint = Cast<UBlueprint>(LoadedAsset))
    {
        if (Blueprint->GeneratedClass)
        {
            SpawnedActor = World->SpawnActor<AActor>(Blueprint->GeneratedClass, Location, Rotation);
            if (SpawnedActor)
            {
                SpawnedActor->SetActorScale3D(Scale);
                SpawnedActor->SetActorLabel(UniqueActorName);
            }
        }
    }
    else if (UBlueprintGeneratedClass* BlueprintClass = Cast<UBlueprintGeneratedClass>(LoadedAsset))
    {
        SpawnedActor = World->SpawnActor<AActor>(BlueprintClass, Location, Rotation);
        if (SpawnedActor)
        {
            SpawnedActor->SetActorScale3D(Scale);
            SpawnedActor->SetActorLabel(UniqueActorName);
        }
    }

    if (SpawnedActor)
    {
        // Store the actor with its unique name
        PlacedActors.Add(UniqueActorName, SpawnedActor);

        OutMessage = FString::Printf(TEXT("✅ Placed %s at location (%.0f, %.0f, %.0f)"), 
            *UniqueActorName, Location.X, Location.Y, Location.Z);
        
        // Select the newly placed actor
        GEditor->SelectActor(SpawnedActor, true, true);
        
        return true;
    }

    OutMessage = FString::Printf(TEXT("Failed to spawn actor from asset: %s"), *AssetPath);
    return false;
}

bool USceneGenieActionExecutor::ExecuteRotateAsset(
    const FSceneGenieAction& Action,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetId = Action.Parameters.FindRef(TEXT("asset_id"));
    FString RotationStr = Action.Parameters.FindRef(TEXT("rotation"));
    FString RelativeStr = Action.Parameters.FindRef(TEXT("relative"));
    
    if (AssetId.IsEmpty() || RotationStr.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_id or rotation parameter");
        return false;
    }

    AActor* ActorToRotate = GetActorByIdOrSelected(AssetId, PlacedActors, OutMessage);
    if (!ActorToRotate)
    {
        return false;
    }

    FRotator NewRotation = ParseRotator(RotationStr);
    bool bRelative = RelativeStr.ToLower() == TEXT("true");

    if (bRelative)
    {
        ActorToRotate->AddActorWorldRotation(NewRotation);
    }
    else
    {
        ActorToRotate->SetActorRotation(NewRotation);
    }

    OutMessage = FString::Printf(TEXT("✅ Rotated %s to (Pitch: %.1f, Yaw: %.1f, Roll: %.1f)"), 
        *ActorToRotate->GetActorLabel(), NewRotation.Pitch, NewRotation.Yaw, NewRotation.Roll);
    
    return true;
}

bool USceneGenieActionExecutor::ExecuteSetScale(
    const FSceneGenieAction& Action,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetId = Action.Parameters.FindRef(TEXT("asset_id"));
    FString ScaleStr = Action.Parameters.FindRef(TEXT("scale"));
    
    if (AssetId.IsEmpty() || ScaleStr.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_id or scale parameter");
        return false;
    }

    AActor* ActorToScale = GetActorByIdOrSelected(AssetId, PlacedActors, OutMessage);
    if (!ActorToScale)
    {
        return false;
    }

    FVector NewScale = ParseVector(ScaleStr);
    ActorToScale->SetActorScale3D(NewScale);

    OutMessage = FString::Printf(TEXT("✅ Scaled %s to (%.1f, %.1f, %.1f)"), 
        *ActorToScale->GetActorLabel(), NewScale.X, NewScale.Y, NewScale.Z);
    
    return true;
}

bool USceneGenieActionExecutor::ExecuteAddLighting(
    const FSceneGenieAction& Action,
    UWorld* World,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString LightType = Action.Parameters.FindRef(TEXT("light_type")).ToLower();
    FString LocationStr = Action.Parameters.FindRef(TEXT("location"));
    FString IntensityStr = Action.Parameters.FindRef(TEXT("intensity"));
    FString ColorStr = Action.Parameters.FindRef(TEXT("color"));

    if (LightType.IsEmpty() || LocationStr.IsEmpty())
    {
        OutMessage = TEXT("Missing light_type or location parameter");
        return false;
    }

    FVector Location = ParseVector(LocationStr);
    float Intensity = IntensityStr.IsEmpty() ? 1000.0f : FCString::Atof(*IntensityStr);
    FLinearColor Color = ColorStr.IsEmpty() ? FLinearColor::White : ParseColor(ColorStr);

    AActor* LightActor = nullptr;

    if (LightType == TEXT("point"))
    {
        APointLight* PointLight = World->SpawnActor<APointLight>(Location, FRotator::ZeroRotator);
        if (PointLight)
        {
            PointLight->GetLightComponent()->SetIntensity(Intensity);
            PointLight->GetLightComponent()->SetLightColor(Color);
            PointLight->SetActorLabel(TEXT("PointLight"));
            LightActor = PointLight;
        }
    }
    else if (LightType == TEXT("spot"))
    {
        ASpotLight* SpotLight = World->SpawnActor<ASpotLight>(Location, FRotator(-90.0f, 0.0f, 0.0f));
        if (SpotLight)
        {
            SpotLight->GetLightComponent()->SetIntensity(Intensity);
            SpotLight->GetLightComponent()->SetLightColor(Color);
            SpotLight->SetActorLabel(TEXT("SpotLight"));
            LightActor = SpotLight;
        }
    }
    else if (LightType == TEXT("directional"))
    {
        ADirectionalLight* DirectionalLight = World->SpawnActor<ADirectionalLight>(Location, FRotator(-45.0f, 0.0f, 0.0f));
        if (DirectionalLight)
        {
            DirectionalLight->GetLightComponent()->SetIntensity(Intensity);
            DirectionalLight->GetLightComponent()->SetLightColor(Color);
            DirectionalLight->SetActorLabel(TEXT("DirectionalLight"));
            LightActor = DirectionalLight;
        }
    }
    else if (LightType == TEXT("rect"))
    {
        ARectLight* RectLight = World->SpawnActor<ARectLight>(Location, FRotator::ZeroRotator);
        if (RectLight)
        {
            RectLight->GetLightComponent()->SetIntensity(Intensity);
            RectLight->GetLightComponent()->SetLightColor(Color);
            RectLight->SetActorLabel(TEXT("RectLight"));
            LightActor = RectLight;
        }
    }
    else if (LightType == TEXT("sky"))
    {
        ASkyLight* SkyLight = World->SpawnActor<ASkyLight>(Location, FRotator::ZeroRotator);
        if (SkyLight)
        {
            SkyLight->GetLightComponent()->SetIntensity(Intensity);
            SkyLight->SetActorLabel(TEXT("SkyLight"));
            LightActor = SkyLight;
        }
    }

    if (LightActor)
    {
        // Store the light actor with its label
        PlacedActors.Add(LightActor->GetActorLabel(), LightActor);

        OutMessage = FString::Printf(TEXT("✅ Added %s light at (%.0f, %.0f, %.0f) with intensity %.0f"), 
            *LightType, Location.X, Location.Y, Location.Z, Intensity);
        
        GEditor->SelectActor(LightActor, true, true);
        return true;
    }

    OutMessage = FString::Printf(TEXT("Failed to create %s light"), *LightType);
    return false;
}

bool USceneGenieActionExecutor::ExecuteAlignToSurface(
    const FSceneGenieAction& Action,
    UWorld* World,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetId = Action.Parameters.FindRef(TEXT("asset_id"));
    FString TraceDirectionStr = Action.Parameters.FindRef(TEXT("trace_direction"));
    FString OffsetStr = Action.Parameters.FindRef(TEXT("offset"));

    if (AssetId.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_id parameter");
        return false;
    }

    AActor* Actor = GetActorByIdOrSelected(AssetId, PlacedActors, OutMessage);
    if (!Actor)
    {
        return false;
    }
    FVector TraceDirection = TraceDirectionStr.IsEmpty() ? FVector(0, 0, -1) : ParseVector(TraceDirectionStr);
    float Offset = OffsetStr.IsEmpty() ? 0.0f : FCString::Atof(*OffsetStr);

    // Perform line trace
    FVector StartLocation = Actor->GetActorLocation();
    FVector EndLocation = StartLocation + (TraceDirection * 10000.0f);
    
    FHitResult HitResult;
    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(Actor);

    if (World->LineTraceSingleByChannel(HitResult, StartLocation, EndLocation, ECC_WorldStatic, QueryParams))
    {
        // Calculate new position
        FBox ActorBounds = Actor->GetComponentsBoundingBox();
        float ActorHalfHeight = ActorBounds.GetExtent().Z;
        
        FVector NewLocation = HitResult.Location;
        NewLocation.Z += ActorHalfHeight + Offset;
        
        Actor->SetActorLocation(NewLocation);
        
        OutMessage = FString::Printf(TEXT("✅ Aligned %s to surface at height %.0f"), 
            *Actor->GetActorLabel(), NewLocation.Z);
        return true;
    }

    OutMessage = FString::Printf(TEXT("No surface found below %s"), *Actor->GetActorLabel());
    return false;
}

bool USceneGenieActionExecutor::ExecuteApplyMaterial(
    const FSceneGenieAction& Action,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetId = Action.Parameters.FindRef(TEXT("asset_id"));
    FString MaterialPath = Action.Parameters.FindRef(TEXT("material_path"));
    FString SlotIndexStr = Action.Parameters.FindRef(TEXT("slot_index"));

    if (AssetId.IsEmpty() || MaterialPath.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_id or material_path parameter");
        return false;
    }

    AActor* Actor = GetActorByIdOrSelected(AssetId, PlacedActors, OutMessage);
    if (!Actor)
    {
        return false;
    }

    int32 SlotIndex = SlotIndexStr.IsEmpty() ? 0 : FCString::Atoi(*SlotIndexStr);

    // Load material
    FSoftObjectPath MaterialPathObj(MaterialPath);
    UMaterialInterface* Material = Cast<UMaterialInterface>(MaterialPathObj.TryLoad());
    
    if (!Material)
    {
        OutMessage = FString::Printf(TEXT("Failed to load material: %s"), *MaterialPath);
        return false;
    }

    // Find mesh component
    UStaticMeshComponent* StaticMeshComp = Actor->FindComponentByClass<UStaticMeshComponent>();
    
    if (StaticMeshComp)
    {
        StaticMeshComp->SetMaterial(SlotIndex, Material);
        OutMessage = FString::Printf(TEXT("✅ Applied material to %s at slot %d"), 
            *Actor->GetActorLabel(), SlotIndex);
        return true;
    }

    USkeletalMeshComponent* SkeletalMeshComp = Actor->FindComponentByClass<USkeletalMeshComponent>();
    if (SkeletalMeshComp)
    {
        SkeletalMeshComp->SetMaterial(SlotIndex, Material);
        OutMessage = FString::Printf(TEXT("✅ Applied material to %s at slot %d"), 
            *Actor->GetActorLabel(), SlotIndex);
        return true;
    }

    OutMessage = FString::Printf(TEXT("No mesh component found on %s"), *Actor->GetActorLabel());
    return false;
}

bool USceneGenieActionExecutor::ExecuteGroupAssets(
    const FSceneGenieAction& Action,
    UWorld* World,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetIdsStr = Action.Parameters.FindRef(TEXT("asset_ids"));
    FString GroupName = Action.Parameters.FindRef(TEXT("group_name"));

    if (AssetIdsStr.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_ids parameter");
        return false;
    }

    // Parse asset IDs array
    TArray<FString> AssetIds;
    TSharedPtr<FJsonValue> JsonValue;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(AssetIdsStr);
    
    if (FJsonSerializer::Deserialize(Reader, JsonValue) && JsonValue->Type == EJson::Array)
    {
        for (const auto& IdValue : JsonValue->AsArray())
        {
            AssetIds.Add(IdValue->AsString());
        }
    }

    if (AssetIds.Num() == 0)
    {
        OutMessage = TEXT("No valid asset IDs found");
        return false;
    }

    // Find all actors
    TArray<AActor*> ActorsToGroup;
    for (const FString& AssetId : AssetIds)
    {
        FString ErrorMsg;
        AActor* Actor = GetActorByIdOrSelected(AssetId, PlacedActors, ErrorMsg);
        if (Actor)
        {
            ActorsToGroup.Add(Actor);
        }
    }

    if (ActorsToGroup.Num() < 2)
    {
        OutMessage = TEXT("Need at least 2 actors to create a group");
        return false;
    }

    // Create a parent actor for the group
    AActor* GroupActor = World->SpawnActor<AActor>();
    if (!GroupActor)
    {
        OutMessage = TEXT("Failed to create group actor");
        return false;
    }

    GroupActor->SetActorLabel(GroupName.IsEmpty() ? TEXT("Group") : GroupName);

    // Calculate center position
    FVector GroupCenter = FVector::ZeroVector;
    for (AActor* Actor : ActorsToGroup)
    {
        GroupCenter += Actor->GetActorLocation();
    }
    GroupCenter /= ActorsToGroup.Num();
    GroupActor->SetActorLocation(GroupCenter);

    // Attach all actors to the group
    for (AActor* Actor : ActorsToGroup)
    {
        Actor->AttachToActor(GroupActor, FAttachmentTransformRules::KeepWorldTransform);
    }

    // Store the group actor
    if (!GroupName.IsEmpty())
    {
        PlacedActors.Add(GroupName, GroupActor);
    }

    OutMessage = FString::Printf(TEXT("✅ Grouped %d actors as '%s'"), 
        ActorsToGroup.Num(), *GroupActor->GetActorLabel());
    
    GEditor->SelectActor(GroupActor, true, true);
    return true;
}

bool USceneGenieActionExecutor::ExecuteDistributeInBounds(
    const FSceneGenieAction& Action,
    UWorld* World,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& AvailableAssets,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetPathsStr = Action.Parameters.FindRef(TEXT("asset_paths"));
    FString BoundsMinStr = Action.Parameters.FindRef(TEXT("bounds_min"));
    FString BoundsMaxStr = Action.Parameters.FindRef(TEXT("bounds_max"));
    FString CountStr = Action.Parameters.FindRef(TEXT("count"));
    FString Pattern = Action.Parameters.FindRef(TEXT("pattern")).ToLower();
    FString AlignToSurfaceStr = Action.Parameters.FindRef(TEXT("align_to_surface"));

    if (AssetPathsStr.IsEmpty() || BoundsMinStr.IsEmpty() || BoundsMaxStr.IsEmpty() || CountStr.IsEmpty())
    {
        OutMessage = TEXT("Missing required parameters");
        return false;
    }

    // Parse parameters
    FVector BoundsMin = ParseVector(BoundsMinStr);
    FVector BoundsMax = ParseVector(BoundsMaxStr);
    int32 Count = FCString::Atoi(*CountStr);
    bool bAlignToSurface = AlignToSurfaceStr.IsEmpty() || AlignToSurfaceStr.ToLower() == TEXT("true");

    // Parse asset paths array
    TArray<FString> AssetPaths;
    TSharedPtr<FJsonValue> JsonValue;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(AssetPathsStr);
    
    if (FJsonSerializer::Deserialize(Reader, JsonValue) && JsonValue->Type == EJson::Array)
    {
        for (const auto& PathValue : JsonValue->AsArray())
        {
            AssetPaths.Add(PathValue->AsString());
        }
    }

    if (AssetPaths.Num() == 0)
    {
        OutMessage = TEXT("No valid asset paths found");
        return false;
    }

    int32 PlacedCount = 0;
    TArray<FString> PlacedActorNames; // Track names of placed actors for alignment

    if (Pattern == TEXT("grid"))
    {
        // Calculate grid dimensions
        int32 GridSize = FMath::CeilToInt(FMath::Sqrt(static_cast<float>(Count)));
        float StepX = (BoundsMax.X - BoundsMin.X) / (GridSize - 1);
        float StepY = (BoundsMax.Y - BoundsMin.Y) / (GridSize - 1);

        for (int32 i = 0; i < Count && i < GridSize * GridSize; i++)
        {
            int32 GridX = i % GridSize;
            int32 GridY = i / GridSize;

            FVector Location(
                BoundsMin.X + GridX * StepX,
                BoundsMin.Y + GridY * StepY,
                (BoundsMin.Z + BoundsMax.Z) * 0.5f
            );

            // Create place action
            FSceneGenieAction PlaceAction(TEXT("place_asset"));
            PlaceAction.Parameters.Add(TEXT("asset_path"), AssetPaths[i % AssetPaths.Num()]);
            PlaceAction.Parameters.Add(TEXT("location"), FString::Printf(TEXT("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f}"), 
                Location.X, Location.Y, Location.Z));

            FString PlaceMessage;
            int32 PrevActorCount = PlacedActors.Num();
            if (ExecutePlaceAsset(PlaceAction, World, AvailableAssets, PlacedActors, PlaceMessage))
            {
                PlacedCount++;
                
                // Find the newly placed actor by checking which actor was added
                if (PlacedActors.Num() > PrevActorCount)
                {
                    FString NewActorName;
                    for (const auto& Pair : PlacedActors)
                    {
                        if (!PlacedActorNames.Contains(Pair.Key))
                        {
                            NewActorName = Pair.Key;
                            PlacedActorNames.Add(NewActorName);
                            break;
                        }
                    }
                    
                    // Align to surface if requested
                    if (bAlignToSurface && !NewActorName.IsEmpty())
                    {
                        FSceneGenieAction AlignAction(TEXT("align_to_surface"));
                        AlignAction.Parameters.Add(TEXT("asset_id"), NewActorName);
                        FString AlignMessage;
                        ExecuteAlignToSurface(AlignAction, World, PlacedActors, AlignMessage);
                    }
                }
            }
        }
    }
    else if (Pattern == TEXT("random"))
    {
        for (int32 i = 0; i < Count; i++)
        {
            FVector Location(
                FMath::FRandRange(BoundsMin.X, BoundsMax.X),
                FMath::FRandRange(BoundsMin.Y, BoundsMax.Y),
                (BoundsMin.Z + BoundsMax.Z) * 0.5f
            );

            // Create place action
            FSceneGenieAction PlaceAction(TEXT("place_asset"));
            PlaceAction.Parameters.Add(TEXT("asset_path"), AssetPaths[FMath::RandRange(0, AssetPaths.Num() - 1)]);
            PlaceAction.Parameters.Add(TEXT("location"), FString::Printf(TEXT("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f}"), 
                Location.X, Location.Y, Location.Z));

            FString PlaceMessage;
            int32 PrevActorCount = PlacedActors.Num();
            if (ExecutePlaceAsset(PlaceAction, World, AvailableAssets, PlacedActors, PlaceMessage))
            {
                PlacedCount++;
                
                // Find the newly placed actor
                if (PlacedActors.Num() > PrevActorCount)
                {
                    FString NewActorName;
                    for (const auto& Pair : PlacedActors)
                    {
                        if (!PlacedActorNames.Contains(Pair.Key))
                        {
                            NewActorName = Pair.Key;
                            PlacedActorNames.Add(NewActorName);
                            break;
                        }
                    }
                    
                    // Align to surface if requested
                    if (bAlignToSurface && !NewActorName.IsEmpty())
                    {
                        FSceneGenieAction AlignAction(TEXT("align_to_surface"));
                        AlignAction.Parameters.Add(TEXT("asset_id"), NewActorName);
                        FString AlignMessage;
                        ExecuteAlignToSurface(AlignAction, World, PlacedActors, AlignMessage);
                    }
                }
            }
        }
    }
    else if (Pattern == TEXT("circular"))
    {
        FVector Center = (BoundsMin + BoundsMax) * 0.5f;
        float Radius = FMath::Min(BoundsMax.X - BoundsMin.X, BoundsMax.Y - BoundsMin.Y) * 0.5f;
        float AngleStep = 360.0f / Count;

        for (int32 i = 0; i < Count; i++)
        {
            float Angle = FMath::DegreesToRadians(i * AngleStep);
            FVector Location(
                Center.X + Radius * FMath::Cos(Angle),
                Center.Y + Radius * FMath::Sin(Angle),
                Center.Z
            );

            // Create place action
            FSceneGenieAction PlaceAction(TEXT("place_asset"));
            PlaceAction.Parameters.Add(TEXT("asset_path"), AssetPaths[i % AssetPaths.Num()]);
            PlaceAction.Parameters.Add(TEXT("location"), FString::Printf(TEXT("{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f}"), 
                Location.X, Location.Y, Location.Z));

            FString PlaceMessage;
            int32 PrevActorCount = PlacedActors.Num();
            if (ExecutePlaceAsset(PlaceAction, World, AvailableAssets, PlacedActors, PlaceMessage))
            {
                PlacedCount++;
                
                // Find the newly placed actor
                if (PlacedActors.Num() > PrevActorCount)
                {
                    FString NewActorName;
                    for (const auto& Pair : PlacedActors)
                    {
                        if (!PlacedActorNames.Contains(Pair.Key))
                        {
                            NewActorName = Pair.Key;
                            PlacedActorNames.Add(NewActorName);
                            break;
                        }
                    }
                    
                    // Align to surface if requested
                    if (bAlignToSurface && !NewActorName.IsEmpty())
                    {
                        FSceneGenieAction AlignAction(TEXT("align_to_surface"));
                        AlignAction.Parameters.Add(TEXT("asset_id"), NewActorName);
                        FString AlignMessage;
                        ExecuteAlignToSurface(AlignAction, World, PlacedActors, AlignMessage);
                    }
                }
            }
        }
    }

    OutMessage = FString::Printf(TEXT("✅ Distributed %d assets in %s pattern"), PlacedCount, *Pattern);
    return PlacedCount > 0;
}

bool USceneGenieActionExecutor::ExecuteDeleteAsset(
    const FSceneGenieAction& Action,
    TMap<FString, AActor*>& PlacedActors,
    FString& OutMessage)
{
    FString AssetId = Action.Parameters.FindRef(TEXT("asset_id"));
    
    if (AssetId.IsEmpty())
    {
        OutMessage = TEXT("Missing asset_id parameter");
        return false;
    }

    AActor* ActorToDelete = GetActorByIdOrSelected(AssetId, PlacedActors, OutMessage);
    if (!ActorToDelete)
    {
        return false;
    }

    FString ActorLabel = ActorToDelete->GetActorLabel();
    
    // Ask for user confirmation
    FText DialogText = FText::Format(
        NSLOCTEXT("SceneGenie", "DeleteConfirmation", "The AI generated an action to delete '{0}'.\n\nAre you sure you want to proceed?"),
        FText::FromString(ActorLabel)
    );

    EAppReturnType::Type UserResponse = FMessageDialog::Open(EAppMsgType::YesNo, DialogText);

    if (UserResponse == EAppReturnType::Yes)
    {
        // Remove from PlacedActors map
        for (auto It = PlacedActors.CreateIterator(); It; ++It)
        {
            if (It.Value() == ActorToDelete)
            {
                It.RemoveCurrent();
            }
        }

        // Destroy the actor
        ActorToDelete->Destroy();

        OutMessage = FString::Printf(TEXT("✅ Deleted %s"), *ActorLabel);
        return true;
    }
    else
    {
        OutMessage = FString::Printf(TEXT("❌ Deletion of %s cancelled by user."), *ActorLabel);
        return false;
    }
}

// Helper function implementations
FVector USceneGenieActionExecutor::ParseVector(const FString& VectorString)
{
    FVector Result = FVector::ZeroVector;
    
    // Try to parse JSON format {"x": 0, "y": 0, "z": 0}
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(VectorString);
    
    if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
    {
        JsonObject->TryGetNumberField(TEXT("x"), Result.X);
        JsonObject->TryGetNumberField(TEXT("y"), Result.Y);
        JsonObject->TryGetNumberField(TEXT("z"), Result.Z);
    }
    
    return Result;
}

FRotator USceneGenieActionExecutor::ParseRotator(const FString& RotatorString)
{
    FRotator Result = FRotator::ZeroRotator;
    
    // Try to parse JSON format {"pitch": 0, "yaw": 0, "roll": 0}
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RotatorString);
    
    if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
    {
        JsonObject->TryGetNumberField(TEXT("pitch"), Result.Pitch);
        JsonObject->TryGetNumberField(TEXT("yaw"), Result.Yaw);
        JsonObject->TryGetNumberField(TEXT("roll"), Result.Roll);
    }
    
    return Result;
}

FLinearColor USceneGenieActionExecutor::ParseColor(const FString& ColorString)
{
    FLinearColor Result = FLinearColor::White;
    
    // Try to parse JSON format {"r": 1.0, "g": 1.0, "b": 1.0}
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ColorString);
    
    if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
    {
        JsonObject->TryGetNumberField(TEXT("r"), Result.R);
        JsonObject->TryGetNumberField(TEXT("g"), Result.G);
        JsonObject->TryGetNumberField(TEXT("b"), Result.B);
        Result.A = 1.0f; // Default alpha
        JsonObject->TryGetNumberField(TEXT("a"), Result.A);
    }
    
    return Result;
}

TSharedPtr<FSceneGenieAssetData> USceneGenieActionExecutor::FindAssetByPath(
    const FString& AssetPath,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& AvailableAssets)
{
    for (const TSharedPtr<FSceneGenieAssetData>& Asset : AvailableAssets)
    {
        if (Asset.IsValid() && Asset->AssetPath == AssetPath)
        {
            return Asset;
        }
    }
    return nullptr;
}

AActor* USceneGenieActionExecutor::GetActorByIdOrSelected(
    const FString& AssetId,
    const TMap<FString, AActor*>& PlacedActors,
    FString& OutErrorMessage)
{
    // Check if we should use the selected actor by name
    TArray<AActor*> SelectedActors;
    GEditor->GetSelectedActors()->GetSelectedObjects<AActor>(SelectedActors);
    
    // First check if AssetId matches any selected actor's name
    for (AActor* SelectedActor : SelectedActors)
    {
        if (SelectedActor && SelectedActor->GetActorLabel() == AssetId)
        {
            return SelectedActor;
        }
    }
    
    // Also check if user is referring to "selected" and we have exactly one selected actor
    if (AssetId.ToLower() == TEXT("selected") && SelectedActors.Num() == 1)
    {
        return SelectedActors[0];
    }
    
    // Check placed actors map
    AActor* const* FoundActor = PlacedActors.Find(AssetId);
    if (FoundActor && *FoundActor)
    {
        return *FoundActor;
    }
    
    // If not found, generate appropriate error message
    if (AssetId.ToLower() == TEXT("selected"))
    {
        OutErrorMessage = SelectedActors.Num() == 0 ? 
            TEXT("No actor is currently selected") : 
            TEXT("Multiple actors selected. Please specify which one by name.");
    }
    else
    {
        OutErrorMessage = FString::Printf(TEXT("Actor not found: %s"), *AssetId);
    }
    
    return nullptr;
} 