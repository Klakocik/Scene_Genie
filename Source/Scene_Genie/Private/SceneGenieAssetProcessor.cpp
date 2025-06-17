#include "SceneGenieData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "Particles/ParticleSystem.h"
#include "Engine/Blueprint.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeLooping.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Tracks/MovieSceneTrack.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraSimTarget.h"
#include "Landscape/Public/LandscapeInfo.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/AudioComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"

#define LOCTEXT_NAMESPACE "SceneGenieAssetProcessor"

TSharedPtr<FJsonObject> FSceneGenieAssetData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    JsonObject->SetStringField("name", AssetName);
    JsonObject->SetStringField("path", AssetPath);
    JsonObject->SetStringField("class", AssetClass ? AssetClass->GetName() : TEXT("None"));
    
    // Add asset type
    FString AssetTypeStr;
    UEnum* AssetTypeEnum = StaticEnum<ESceneGenieAssetType>();
    if (AssetTypeEnum)
    {
        AssetTypeStr = AssetTypeEnum->GetNameStringByValue(static_cast<int64>(AssetType));
        // Remove the enum prefix if present
        AssetTypeStr.RemoveFromStart("ESceneGenieAssetType::");
    }
    JsonObject->SetStringField("assetType", AssetTypeStr);
    
    // Add box extent
    TSharedPtr<FJsonObject> ExtentObject = MakeShared<FJsonObject>();
    ExtentObject->SetNumberField("x", BoxExtent.X);
    ExtentObject->SetNumberField("y", BoxExtent.Y);
    ExtentObject->SetNumberField("z", BoxExtent.Z);
    JsonObject->SetObjectField("boxExtent", ExtentObject);
    
    // Add custom properties
    TSharedPtr<FJsonObject> CustomPropsObject = MakeShared<FJsonObject>();
    for (const auto& Pair : CustomProperties)
    {
        CustomPropsObject->SetStringField(Pair.Key, Pair.Value);
    }
    JsonObject->SetObjectField("customProperties", CustomPropsObject);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieStaticMeshData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("numTriangles", NumTriangles);
    JsonObject->SetNumberField("numLODs", NumLODs);
    
    // Add bounding sphere radius
    TSharedPtr<FJsonObject> SphereObject = MakeShared<FJsonObject>();
    SphereObject->SetNumberField("x", BoundingSphereRadius.X);
    SphereObject->SetNumberField("y", BoundingSphereRadius.Y);
    SphereObject->SetNumberField("z", BoundingSphereRadius.Z);
    JsonObject->SetObjectField("boundingSphereRadius", SphereObject);
    
    // Add material slots
    TArray<TSharedPtr<FJsonValue>> MaterialSlotArray;
    for (const FString& Slot : MaterialSlots)
    {
        MaterialSlotArray.Add(MakeShared<FJsonValueString>(Slot));
    }
    JsonObject->SetArrayField("materialSlots", MaterialSlotArray);
    
    JsonObject->SetBoolField("hasCollision", bHasCollision);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieSkeletalMeshData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("numBones", NumBones);
    
    // Add bone names
    TArray<TSharedPtr<FJsonValue>> BoneNameArray;
    for (const FString& BoneName : BoneNames)
    {
        BoneNameArray.Add(MakeShared<FJsonValueString>(BoneName));
    }
    JsonObject->SetArrayField("boneNames", BoneNameArray);
    
    // Add material slots
    TArray<TSharedPtr<FJsonValue>> MaterialSlotArray;
    for (const FString& Slot : MaterialSlots)
    {
        MaterialSlotArray.Add(MakeShared<FJsonValueString>(Slot));
    }
    JsonObject->SetArrayField("materialSlots", MaterialSlotArray);
    
    JsonObject->SetBoolField("hasRootMotion", bHasRootMotion);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieAnimationData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("duration", Duration);
    JsonObject->SetBoolField("isLooping", bIsLooping);
    JsonObject->SetStringField("animationType", AnimType);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieTextureData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("width", SizeX);
    JsonObject->SetNumberField("height", SizeY);
    JsonObject->SetStringField("textureType", TextureType);
    JsonObject->SetStringField("format", Format);
    JsonObject->SetBoolField("hasAlphaChannel", bHasAlphaChannel);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieMaterialData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetBoolField("isTwoSided", bIsTwoSided);
    
    // Add texture parameters
    TArray<TSharedPtr<FJsonValue>> TextureParamArray;
    for (const FString& Param : TextureParameters)
    {
        TextureParamArray.Add(MakeShared<FJsonValueString>(Param));
    }
    JsonObject->SetArrayField("textureParameters", TextureParamArray);
    
    // Add scalar parameters
    TSharedPtr<FJsonObject> ScalarParamsObject = MakeShared<FJsonObject>();
    for (const auto& Pair : ScalarParameters)
    {
        ScalarParamsObject->SetNumberField(Pair.Key, Pair.Value);
    }
    JsonObject->SetObjectField("scalarParameters", ScalarParamsObject);
    
    // Add vector parameters
    TSharedPtr<FJsonObject> VectorParamsObject = MakeShared<FJsonObject>();
    for (const auto& Pair : VectorParameters)
    {
        TSharedPtr<FJsonObject> ColorObject = MakeShared<FJsonObject>();
        ColorObject->SetNumberField("r", Pair.Value.R);
        ColorObject->SetNumberField("g", Pair.Value.G);
        ColorObject->SetNumberField("b", Pair.Value.B);
        ColorObject->SetNumberField("a", Pair.Value.A);
        VectorParamsObject->SetObjectField(Pair.Key, ColorObject);
    }
    JsonObject->SetObjectField("vectorParameters", VectorParamsObject);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieBlueprintData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetStringField("parentClass", ParentClass);
    
    // Add components
    TArray<TSharedPtr<FJsonValue>> ComponentArray;
    for (const FString& Component : Components)
    {
        ComponentArray.Add(MakeShared<FJsonValueString>(Component));
    }
    JsonObject->SetArrayField("components", ComponentArray);
    
    JsonObject->SetBoolField("hasConstructionScript", bHasConstructionScript);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieParticleSystemData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("numEmitters", NumEmitters);
    JsonObject->SetNumberField("duration", Duration);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieNiagaraSystemData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("numEmitters", NumEmitters);
    JsonObject->SetBoolField("hasGPUComputation", bHasGPUComputation);
    
    // Add emitter names
    TArray<TSharedPtr<FJsonValue>> EmitterNameArray;
    for (const FString& Name : EmitterNames)
    {
        EmitterNameArray.Add(MakeShared<FJsonValueString>(Name));
    }
    JsonObject->SetArrayField("emitterNames", EmitterNameArray);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieLevelSequenceData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("duration", Duration);
    JsonObject->SetNumberField("numTracks", NumTracks);
    JsonObject->SetNumberField("numBindings", NumBindings);
    JsonObject->SetStringField("frameRate", FrameRate);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieSoundCueData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("duration", Duration);
    JsonObject->SetNumberField("volumeMultiplier", VolumeMultiplier);
    JsonObject->SetNumberField("pitchMultiplier", PitchMultiplier);
    JsonObject->SetBoolField("isLooping", bIsLooping);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieLandscapeData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("sizeX", SizeX);
    JsonObject->SetNumberField("sizeY", SizeY);
    JsonObject->SetNumberField("componentSizeQuads", ComponentSizeQuads);
    JsonObject->SetNumberField("numComponents", NumComponents);
    
    // Add material layers
    TArray<TSharedPtr<FJsonValue>> LayersArray;
    for (const FString& Layer : MaterialLayers)
    {
        LayersArray.Add(MakeShared<FJsonValueString>(Layer));
    }
    JsonObject->SetArrayField("materialLayers", LayersArray);
    
    return JsonObject;
}

TSharedPtr<FSceneGenieAssetData> USceneGenieAssetProcessor::ProcessAsset(const FAssetData& AssetData)
{
    UObject* AssetObject = AssetData.GetAsset();
    if (!AssetObject)
    {
        return nullptr;
    }
    
    TSharedPtr<FSceneGenieAssetData> ProcessedData;
    
    // Process based on asset type
    if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(AssetObject))
    {
        TSharedPtr<FSceneGenieStaticMeshData> StaticMeshData = MakeShared<FSceneGenieStaticMeshData>();
        
        // Fill common data
        StaticMeshData->AssetData = AssetData;
        StaticMeshData->AssetName = StaticMesh->GetName();
        StaticMeshData->AssetPath = StaticMesh->GetPathName();
        StaticMeshData->AssetClass = StaticMesh->GetClass();
        StaticMeshData->AssetType = ESceneGenieAssetType::StaticMesh;
        StaticMeshData->BoxExtent = StaticMesh->GetBoundingBox().GetExtent();
        
        // Fill static mesh specific data
        StaticMeshData->NumTriangles = 0;
        if (StaticMesh->GetRenderData() && StaticMesh->GetRenderData()->LODResources.Num() > 0)
        {
            const FStaticMeshLODResources& LOD = StaticMesh->GetRenderData()->LODResources[0];
            StaticMeshData->NumTriangles = LOD.IndexBuffer.GetNumIndices() / 3;
        }
        
        StaticMeshData->NumLODs = StaticMesh->GetRenderData() ? StaticMesh->GetRenderData()->LODResources.Num() : 0;
        StaticMeshData->BoundingSphereRadius = FVector(StaticMesh->GetBounds().SphereRadius);
        StaticMeshData->bHasCollision = StaticMesh->GetBodySetup() != nullptr;
        
        // Get material slots
        for (const FStaticMaterial& Material : StaticMesh->GetStaticMaterials())
        {
            FString MaterialSlot = Material.MaterialSlotName.ToString();
            if (!MaterialSlot.IsEmpty())
            {
                StaticMeshData->MaterialSlots.Add(MaterialSlot);
            }
        }
        
        ProcessedData = StaticMeshData;
    }
    else if (USkeletalMesh* SkelMesh = Cast<USkeletalMesh>(AssetObject))
    {
        TSharedPtr<FSceneGenieSkeletalMeshData> SkelMeshData = MakeShared<FSceneGenieSkeletalMeshData>();
        
        // Fill common data
        SkelMeshData->AssetData = AssetData;
        SkelMeshData->AssetName = SkelMesh->GetName();
        SkelMeshData->AssetPath = SkelMesh->GetPathName();
        SkelMeshData->AssetClass = SkelMesh->GetClass();
        SkelMeshData->AssetType = ESceneGenieAssetType::SkeletalMesh;
        SkelMeshData->BoxExtent = SkelMesh->GetImportedBounds().BoxExtent;
        
        // Fill skeletal mesh specific data
        const FSkeletalMeshModel* SkeletalMeshModel = SkelMesh->GetImportedModel();
        if (SkeletalMeshModel && SkeletalMeshModel->LODModels.Num() > 0)
        {
            const FSkeletalMeshLODModel& LODModel = SkeletalMeshModel->LODModels[0];
            SkelMeshData->NumBones = LODModel.RequiredBones.Num();
        }
        
        // Get bone names
        USkeleton* Skeleton = SkelMesh->GetSkeleton();
        if (Skeleton)
        {
            const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
            for (int32 BoneIdx = 0; BoneIdx < RefSkeleton.GetNum(); ++BoneIdx)
            {
                SkelMeshData->BoneNames.Add(RefSkeleton.GetBoneName(BoneIdx).ToString());
            }
        }
        
        // Get material slots
        for (const FSkeletalMaterial& Material : SkelMesh->GetMaterials())
        {
            FString MaterialSlot = Material.MaterialSlotName.ToString();
            if (!MaterialSlot.IsEmpty())
            {
                SkelMeshData->MaterialSlots.Add(MaterialSlot);
            }
        }
        
        ProcessedData = SkelMeshData;
    }
    else if (UAnimSequence* AnimSequence = Cast<UAnimSequence>(AssetObject))
    {
        TSharedPtr<FSceneGenieAnimationData> AnimData = MakeShared<FSceneGenieAnimationData>();
        
        // Fill common data
        AnimData->AssetData = AssetData;
        AnimData->AssetName = AnimSequence->GetName();
        AnimData->AssetPath = AnimSequence->GetPathName();
        AnimData->AssetClass = AnimSequence->GetClass();
        AnimData->AssetType = ESceneGenieAssetType::Animation;
        
        // Fill animation specific data
        AnimData->Duration = AnimSequence->GetPlayLength();
        AnimData->bIsLooping = AnimSequence->RateScale > 0;
        AnimData->AnimType = TEXT("Sequence");
        
        ProcessedData = AnimData;
    }
    else if (UTexture* Texture = Cast<UTexture>(AssetObject))
    {
        TSharedPtr<FSceneGenieTextureData> TextureData = MakeShared<FSceneGenieTextureData>();
        
        // Fill common data
        TextureData->AssetData = AssetData;
        TextureData->AssetName = Texture->GetName();
        TextureData->AssetPath = Texture->GetPathName();
        TextureData->AssetClass = Texture->GetClass();
        TextureData->AssetType = ESceneGenieAssetType::Texture;
        
        // Fill texture specific data
        UTexture2D* Texture2D = Cast<UTexture2D>(Texture);
        if (Texture2D)
        {
            TextureData->SizeX = Texture2D->GetSurfaceWidth();
            TextureData->SizeY = Texture2D->GetSurfaceHeight();
            TextureData->TextureType = TEXT("2D");
        }
        else
        {
            UTextureCube* TextureCube = Cast<UTextureCube>(Texture);
            if (TextureCube)
            {
                TextureData->TextureType = TEXT("Cubemap");
            }
            else
            {
                TextureData->TextureType = TEXT("Other");
            }
        }
        
        TextureData->Format = Texture->GetPixelFormat() != PF_Unknown ? 
            FString(GPixelFormats[Texture->GetPixelFormat()].Name) : TEXT("Unknown");
        TextureData->bHasAlphaChannel = Texture->HasAlphaChannel();
        
        ProcessedData = TextureData;
    }
    else if (UMaterial* Material = Cast<UMaterial>(AssetObject))
    {
        TSharedPtr<FSceneGenieMaterialData> MaterialData = MakeShared<FSceneGenieMaterialData>();
        
        // Fill common data
        MaterialData->AssetData = AssetData;
        MaterialData->AssetName = Material->GetName();
        MaterialData->AssetPath = Material->GetPathName();
        MaterialData->AssetClass = Material->GetClass();
        MaterialData->AssetType = ESceneGenieAssetType::Material;
        
        // Fill material specific data
        MaterialData->bIsTwoSided = Material->IsTwoSided();
        
        // Unfortunately getting texture/scalar/vector parameters requires more complex reflection
        // This would typically require iterating over material expressions and extracting parameters
        // For demo purposes, we're just setting a placeholder
        MaterialData->TextureParameters.Add(TEXT("BaseColor"));
        MaterialData->TextureParameters.Add(TEXT("Normal"));
        MaterialData->ScalarParameters.Add(TEXT("Roughness"), 0.5f);
        MaterialData->ScalarParameters.Add(TEXT("Metallic"), 0.0f);
        MaterialData->VectorParameters.Add(TEXT("BaseColorTint"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
        
        ProcessedData = MaterialData;
    }
    else if (UBlueprint* Blueprint = Cast<UBlueprint>(AssetObject))
    {
        TSharedPtr<FSceneGenieBlueprintData> BlueprintData = MakeShared<FSceneGenieBlueprintData>();
        
        // Fill common data
        BlueprintData->AssetData = AssetData;
        BlueprintData->AssetName = Blueprint->GetName();
        BlueprintData->AssetPath = Blueprint->GetPathName();
        BlueprintData->AssetClass = Blueprint->GetClass();
        BlueprintData->AssetType = ESceneGenieAssetType::Blueprint;
        
        // Fill blueprint specific data
        UClass* ParentClass = Blueprint->ParentClass;
        BlueprintData->ParentClass = ParentClass ? ParentClass->GetName() : TEXT("None");
        BlueprintData->bHasConstructionScript = Blueprint->UbergraphPages.Num() > 0;
        
        // Get components with more detailed information
        if (Blueprint->SimpleConstructionScript)
        {
            TArray<USCS_Node*> AllNodes = Blueprint->SimpleConstructionScript->GetAllNodes();
            
            // First pass - collect detailed component information
            for (USCS_Node* Node : AllNodes)
            {
                if (!Node || !Node->ComponentClass)
                {
                    continue;
                }
                
                FString ComponentInfo;
                
                // Component name and type
                FString ComponentName = Node->GetVariableName().ToString();
                ComponentInfo = FString::Printf(TEXT("%s [%s]"), *ComponentName, *Node->ComponentClass->GetName());
                
                // Add information about the component's mobility
                if (Node->ComponentClass->IsChildOf(USceneComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Scene Component");
                    
                    // Extract mobility setting if available through default object
                    USceneComponent* DefaultSceneComp = Cast<USceneComponent>(Node->ComponentClass->GetDefaultObject());
                    if (DefaultSceneComp)
                    {
                        switch (DefaultSceneComp->Mobility)
                        {
                            case EComponentMobility::Static:
                                ComponentInfo += TEXT(" (Static)");
                                break;
                            case EComponentMobility::Stationary:
                                ComponentInfo += TEXT(" (Stationary)");
                                break;
                            case EComponentMobility::Movable:
                                ComponentInfo += TEXT(" (Movable)");
                                break;
                        }
                    }
                }
                
                // Handle specific component types
                if (Node->ComponentClass->IsChildOf(UStaticMeshComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Static Mesh");
                    
                    // Try to get the static mesh asset if it's set in the component template
                    UStaticMeshComponent* SMTemplate = Cast<UStaticMeshComponent>(Node->GetComponentTemplate());
                    if (SMTemplate && SMTemplate->GetStaticMesh())
                    {
                        ComponentInfo += FString::Printf(TEXT(" (Mesh: %s)"), *SMTemplate->GetStaticMesh()->GetName());
                    }
                }
                else if (Node->ComponentClass->IsChildOf(USkeletalMeshComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Skeletal Mesh");
                    
                    // Try to get the skeletal mesh asset if it's set in the component template
                    USkeletalMeshComponent* SKTemplate = Cast<USkeletalMeshComponent>(Node->GetComponentTemplate());
                    if (SKTemplate && SKTemplate->SkeletalMesh)
                    {
                        ComponentInfo += FString::Printf(TEXT(" (Mesh: %s)"), *SKTemplate->SkeletalMesh->GetName());
                    }
                }
                else if (Node->ComponentClass->IsChildOf(ULightComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Light Component");
                }
                else if (Node->ComponentClass->IsChildOf(UParticleSystemComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Particle System");
                }
                else if (Node->ComponentClass->IsChildOf(UAudioComponent::StaticClass()))
                {
                    ComponentInfo += TEXT(" - Audio Component");
                }
                
                BlueprintData->Components.Add(ComponentInfo);
            }
            
            // Second pass - collect hierarchy information
            for (USCS_Node* Node : AllNodes)
            {
                if (Node && Node->ParentComponentOrVariableName.IsNone() == false)
                {
                    // Record parent-child relationships
                    FString Relationship = FString::Printf(TEXT("%s is child of %s"), 
                        *Node->GetVariableName().ToString(),
                        *Node->ParentComponentOrVariableName.ToString());
                    
                    BlueprintData->Components.Add(TEXT("Hierarchy: ") + Relationship);
                }
            }
        }
        
        // Get inherited components from parent class
        if (Blueprint->GeneratedClass)
        {
            TArray<UActorComponent*> TempCompList;
            Blueprint->GeneratedClass->GetDefaultObject()->GetComponents(TempCompList);
            
            for (UActorComponent* TempComp : TempCompList)
            {
                if (TempComp && TempComp->CreationMethod == EComponentCreationMethod::Native)
                {
                    BlueprintData->Components.Add(FString::Printf(TEXT("Inherited: %s [%s]"), 
                        *TempComp->GetName(), 
                        *TempComp->GetClass()->GetName()));
                }
            }
        }
        
        ProcessedData = BlueprintData;
    }
    else if (UParticleSystem* ParticleSystem = Cast<UParticleSystem>(AssetObject))
    {
        TSharedPtr<FSceneGenieParticleSystemData> ParticleData = MakeShared<FSceneGenieParticleSystemData>();
        
        // Fill common data
        ParticleData->AssetData = AssetData;
        ParticleData->AssetName = ParticleSystem->GetName();
        ParticleData->AssetPath = ParticleSystem->GetPathName();
        ParticleData->AssetClass = ParticleSystem->GetClass();
        ParticleData->AssetType = ESceneGenieAssetType::ParticleSystem;
        
        // Fill particle system specific data
        ParticleData->NumEmitters = ParticleSystem->Emitters.Num();
        
        // Calculate approximate duration
        float MaxDuration = 0.0f;
        for (UParticleEmitter* Emitter : ParticleSystem->Emitters)
        {
            if (Emitter && Emitter->GetMaxLifetime() > MaxDuration)
            {
                MaxDuration = Emitter->GetMaxLifetime();
            }
        }
        ParticleData->Duration = MaxDuration;
        
        ProcessedData = ParticleData;
    }
    else if (UNiagaraSystem* NiagaraSystem = Cast<UNiagaraSystem>(AssetObject))
    {
        TSharedPtr<FSceneGenieNiagaraSystemData> NiagaraData = MakeShared<FSceneGenieNiagaraSystemData>();
        
        // Fill common data
        NiagaraData->AssetData = AssetData;
        NiagaraData->AssetName = NiagaraSystem->GetName();
        NiagaraData->AssetPath = NiagaraSystem->GetPathName();
        NiagaraData->AssetClass = NiagaraSystem->GetClass();
        NiagaraData->AssetType = ESceneGenieAssetType::Niagara;
        
        // Fill Niagara specific data
        NiagaraData->NumEmitters = NiagaraSystem->GetEmitterHandles().Num();
        
        // Get emitter names
        for (const FNiagaraEmitterHandle& Handle : NiagaraSystem->GetEmitterHandles())
        {
            NiagaraData->EmitterNames.Add(Handle.GetName().ToString());
        }
        
        // Check if system has GPU computation
        for (const FNiagaraEmitterHandle& Handle : NiagaraSystem->GetEmitterHandles())
        {
            if (Handle.GetInstance() && Handle.GetInstance()->SimTarget == ENiagaraSimTarget::GPUComputeSim)
            {
                NiagaraData->bHasGPUComputation = true;
                break;
            }
        }
        
        ProcessedData = NiagaraData;
    }
    else if (ULevelSequence* LevelSequence = Cast<ULevelSequence>(AssetObject))
    {
        TSharedPtr<FSceneGenieLevelSequenceData> SequenceData = MakeShared<FSceneGenieLevelSequenceData>();
        
        // Fill common data
        SequenceData->AssetData = AssetData;
        SequenceData->AssetName = LevelSequence->GetName();
        SequenceData->AssetPath = LevelSequence->GetPathName();
        SequenceData->AssetClass = LevelSequence->GetClass();
        SequenceData->AssetType = ESceneGenieAssetType::LevelSequence;
        
        // Fill sequence specific data
        UMovieScene* MovieScene = LevelSequence->GetMovieScene();
        if (MovieScene)
        {
            // Get sequence length
            SequenceData->Duration = MovieScene->GetPlaybackRange().Size<float>();
            
            // Get number of tracks
            SequenceData->NumTracks = MovieScene->GetMasterTracks().Num();
            
            // Get number of bound objects
            SequenceData->NumBindings = MovieScene->GetBindings().Num();
            
            // Frame rate
            SequenceData->FrameRate = MovieScene->GetDisplayRate().ToPrettyText().ToString();
        }
        
        ProcessedData = SequenceData;
    }
    else if (USoundCue* SoundCue = Cast<USoundCue>(AssetObject))
    {
        TSharedPtr<FSceneGenieSoundCueData> SoundData = MakeShared<FSceneGenieSoundCueData>();
        
        // Fill common data
        SoundData->AssetData = AssetData;
        SoundData->AssetName = SoundCue->GetName();
        SoundData->AssetPath = SoundCue->GetPathName();
        SoundData->AssetClass = SoundCue->GetClass();
        SoundData->AssetType = ESceneGenieAssetType::SoundCue;
        
        // Fill sound cue specific data
        SoundData->Duration = SoundCue->GetDuration();
        SoundData->VolumeMultiplier = SoundCue->VolumeMultiplier;
        SoundData->PitchMultiplier = SoundCue->PitchMultiplier;
        
        // Check if sound is looping
        TArray<USoundNode*> SoundNodes;
        SoundCue->RecursiveFindAllNodes(SoundNodes);
        for (USoundNode* Node : SoundNodes)
        {
            if (USoundNodeLooping* LoopingNode = Cast<USoundNodeLooping>(Node))
            {
                SoundData->bIsLooping = true;
                break;
            }
        }
        
        ProcessedData = SoundData;
    }
    else if (ULandscapeInfo* Landscape = Cast<ULandscapeInfo>(AssetObject))
    {
        TSharedPtr<FSceneGenieLandscapeData> LandscapeData = MakeShared<FSceneGenieLandscapeData>();
        
        // Fill common data
        LandscapeData->AssetData = AssetData;
        LandscapeData->AssetName = Landscape->GetName();
        LandscapeData->AssetPath = Landscape->GetPathName();
        LandscapeData->AssetClass = Landscape->GetClass();
        LandscapeData->AssetType = ESceneGenieAssetType::Landscape;
        
        // Fill landscape specific data
        if (ULandscapeInfo* LandscapeInfo = Landscape->GetLandscapeInfo())
        {
            int32 SizeX = 0;
            int32 SizeY = 0;
            LandscapeInfo->GetLandscapeExtent(SizeX, SizeY);
            
            LandscapeData->SizeX = SizeX;
            LandscapeData->SizeY = SizeY;
            LandscapeData->ComponentSizeQuads = LandscapeInfo->ComponentSizeQuads;
            LandscapeData->NumComponents = LandscapeInfo->XYtoComponentMap.Num();
            
            // Get material layers if available
            TArray<FName> LayerNames;
            LandscapeInfo->GetLayerInfoObjectNames(LayerNames);
            
            for (const FName& LayerName : LayerNames)
            {
                LandscapeData->MaterialLayers.Add(LayerName.ToString());
            }
        }
        
        ProcessedData = LandscapeData;
    }
    else
    {
        // Generic handling for other asset types
        ProcessedData = MakeShared<FSceneGenieAssetData>();
        ProcessedData->AssetData = AssetData;
        ProcessedData->AssetName = AssetObject->GetName();
        ProcessedData->AssetPath = AssetObject->GetPathName();
        ProcessedData->AssetClass = AssetObject->GetClass();
        ProcessedData->AssetType = ESceneGenieAssetType::Other;
        
        // Try to extract common properties for unknown asset types
        if (AActor* Actor = Cast<AActor>(AssetObject))
        {
            ProcessedData->CustomProperties.Add(TEXT("ActorClass"), Actor->GetClass()->GetName());
            
            // Get components
            TArray<UActorComponent*> Components = Actor->GetComponents();
            FString ComponentList;
            for (UActorComponent* Component : Components)
            {
                if (!ComponentList.IsEmpty())
                {
                    ComponentList += TEXT(", ");
                }
                ComponentList += Component->GetClass()->GetName();
            }
            
            if (!ComponentList.IsEmpty())
            {
                ProcessedData->CustomProperties.Add(TEXT("Components"), ComponentList);
            }
            
            // Get bounding box
            FBox BoundingBox = Actor->GetComponentsBoundingBox();
            ProcessedData->BoxExtent = BoundingBox.GetExtent();
        }
    }
    
    return ProcessedData;
}

FString USceneGenieAssetProcessor::ConvertAssetsToJson(const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets)
{
    TArray<TSharedPtr<FJsonValue>> AssetsArray;
    
    for (const TSharedPtr<FSceneGenieAssetData>& Asset : Assets)
    {
        if (Asset.IsValid())
        {
            TSharedPtr<FJsonObject> AssetJson = Asset->ToJson();
            AssetsArray.Add(MakeShared<FJsonValueObject>(AssetJson));
        }
    }
    
    TSharedPtr<FJsonObject> RootObject = MakeShared<FJsonObject>();
    RootObject->SetArrayField("assets", AssetsArray);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(RootObject.ToSharedRef(), Writer);
    
    return OutputString;
}

FString FSceneGenieRequestPayload::ToJson() const
{
    TSharedPtr<FJsonObject> PayloadObject = MakeShared<FJsonObject>();
    
    // Add user prompt
    PayloadObject->SetStringField("userPrompt", UserPrompt);
    
    // Add available actions
    TArray<TSharedPtr<FJsonValue>> ActionsArray;
    for (const FString& Action : AvailableActions)
    {
        ActionsArray.Add(MakeShared<FJsonValueString>(Action));
    }
    PayloadObject->SetArrayField("availableActions", ActionsArray);
    
    // Add processed assets
    TArray<TSharedPtr<FJsonValue>> AssetsArray;
    for (const TSharedPtr<FSceneGenieAssetData>& Asset : ProcessedAssets)
    {
        if (Asset.IsValid())
        {
            TSharedPtr<FJsonObject> AssetJson = Asset->ToJson();
            AssetsArray.Add(MakeShared<FJsonValueObject>(AssetJson));
        }
    }
    PayloadObject->SetArrayField("assets", AssetsArray);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(PayloadObject.ToSharedRef(), Writer);
    
    return OutputString;
}

#undef LOCTEXT_NAMESPACE