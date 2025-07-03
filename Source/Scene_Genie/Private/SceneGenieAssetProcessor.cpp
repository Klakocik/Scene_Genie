#include "SceneGenieData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "Particles/ParticleSystem.h"
#include "Engine/Blueprint.h"
#include "NiagaraSystem.h"
#include "Engine/StaticMeshActor.h"
#include "Components/ActorComponent.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
// BodySetup include removed - using GetBodySetup() method from StaticMesh directly
#include "Animation/Skeleton.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNodeLooping.h"
#include "Sound/SoundNode.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/PackageName.h"
#include "Misc/Base64.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Canvas.h"
#include "AssetThumbnail.h"
#include "ObjectTools.h"
// Note: Thumbnail rendering approach simplified for UE5 compatibility
// Using custom implementation that works reliably
#include "EngineUtils.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SceneCapture2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

// Add proper UE5 thumbnail system includes
#include "ThumbnailRendering/ThumbnailManager.h"
#include "ThumbnailRendering/ThumbnailRenderer.h"
#include "RenderingThread.h"
#include "ImageUtils.h"

#define LOCTEXT_NAMESPACE "SceneGenieAssetProcessor"

// Static cache variables
TMap<FString, USceneGenieAssetProcessor::FThumbnailCacheEntry> USceneGenieAssetProcessor::ThumbnailCache;
int32 USceneGenieAssetProcessor::MaxCacheSize = 100;
float USceneGenieAssetProcessor::CacheExpirationMinutes = 60.0f;
bool USceneGenieAssetProcessor::bCacheInitialized = false;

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
    ExtentObject->SetNumberField("x", FMath::RoundToFloat(BoxExtent.X * 100.0f) / 100.0f);
    ExtentObject->SetNumberField("y", FMath::RoundToFloat(BoxExtent.Y * 100.0f) / 100.0f);
    ExtentObject->SetNumberField("z", FMath::RoundToFloat(BoxExtent.Z * 100.0f) / 100.0f);
    JsonObject->SetObjectField("boxExtent", ExtentObject);
    
    // Add pivot offset
    TSharedPtr<FJsonObject> PivotObject = MakeShared<FJsonObject>();
    PivotObject->SetNumberField("x", FMath::RoundToFloat(PivotOffset.X * 100.0f) / 100.0f);
    PivotObject->SetNumberField("y", FMath::RoundToFloat(PivotOffset.Y * 100.0f) / 100.0f);
    PivotObject->SetNumberField("z", FMath::RoundToFloat(PivotOffset.Z * 100.0f) / 100.0f);
    JsonObject->SetObjectField("pivotOffset", PivotObject);
    
    // Add thumbnail if available and not a fallback
    if (!ThumbnailBase64.IsEmpty() && !bIsFallbackThumbnail)
    {
        JsonObject->SetStringField("thumbnail", ThumbnailBase64);
    }
    
    // Add custom properties
    TSharedPtr<FJsonObject> CustomPropsObject = MakeShared<FJsonObject>();
    for (const auto& Pair : CustomProperties)
    {
        CustomPropsObject->SetStringField(Pair.Key, Pair.Value);
    }
    JsonObject->SetObjectField("customProperties", CustomPropsObject);
    
    // Add enhanced properties
    JsonObject->SetObjectField("visualProperties", VisualProperties.ToJson());
    JsonObject->SetObjectField("semanticInfo", SemanticInfo.ToJson());
    JsonObject->SetObjectField("performanceMetrics", PerformanceMetrics.ToJson());
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieStaticMeshData::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = FSceneGenieAssetData::ToJson();
    
    JsonObject->SetNumberField("numTriangles", NumTriangles);
    JsonObject->SetNumberField("numLODs", NumLODs);
    
    // Add bounding sphere radius
    TSharedPtr<FJsonObject> SphereObject = MakeShared<FJsonObject>();
    SphereObject->SetNumberField("x", FMath::RoundToFloat(BoundingSphereRadius.X * 100.0f) / 100.0f);
    SphereObject->SetNumberField("y", FMath::RoundToFloat(BoundingSphereRadius.Y * 100.0f) / 100.0f);
    SphereObject->SetNumberField("z", FMath::RoundToFloat(BoundingSphereRadius.Z * 100.0f) / 100.0f);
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
        
        // Calculate pivot offset (from bounds center to origin)
        FBox BoundingBox = StaticMesh->GetBoundingBox();
        FVector BoundsCenter = BoundingBox.GetCenter();
        StaticMeshData->PivotOffset = -BoundsCenter; // Offset from center to pivot (origin)
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        StaticMeshData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            StaticMeshData->bIsFallbackThumbnail = true;
            StaticMeshData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            StaticMeshData->bIsFallbackThumbnail = false;
        }
        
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
        
        // Calculate pivot offset (from bounds center to origin)
        FBoxSphereBounds ImportedBounds = SkelMesh->GetImportedBounds();
        SkelMeshData->PivotOffset = -ImportedBounds.Origin; // Offset from center to pivot (origin)
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        SkelMeshData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            SkelMeshData->bIsFallbackThumbnail = true;
            SkelMeshData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            SkelMeshData->bIsFallbackThumbnail = false;
        }
        
        // Fill skeletal mesh specific data
        // Get bone count from the skeleton
        USkeleton* Skeleton = SkelMesh->GetSkeleton();
        if (Skeleton)
        {
            SkelMeshData->NumBones = Skeleton->GetReferenceSkeleton().GetNum();
            
            // Get bone names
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        AnimData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            AnimData->bIsFallbackThumbnail = true;
            AnimData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            AnimData->bIsFallbackThumbnail = false;
        }
        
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        TextureData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            TextureData->bIsFallbackThumbnail = true;
            TextureData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            TextureData->bIsFallbackThumbnail = false;
        }
        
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
        
        // For texture format, we'll use a simplified approach
        if (Texture2D)
        {
            TextureData->Format = TEXT("2D Texture");
        }
        else
        {
            TextureData->Format = TEXT("Unknown");
        }
        // Check for alpha channel based on texture type
        if (Texture2D)
        {
            // Check common texture formats that have alpha
            TextureData->bHasAlphaChannel = (Texture2D->GetPixelFormat() == PF_B8G8R8A8 || 
                                             Texture2D->GetPixelFormat() == PF_DXT5 ||
                                             Texture2D->GetPixelFormat() == PF_BC7);
        }
        else
        {
            TextureData->bHasAlphaChannel = false;
        }
        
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        MaterialData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            MaterialData->bIsFallbackThumbnail = true;
            MaterialData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            MaterialData->bIsFallbackThumbnail = false;
        }
        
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        BlueprintData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            BlueprintData->bIsFallbackThumbnail = true;
            BlueprintData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            BlueprintData->bIsFallbackThumbnail = false;
        }
        
        // Fill blueprint specific data
        UClass* ParentClass = Blueprint->ParentClass;
        BlueprintData->ParentClass = ParentClass ? ParentClass->GetName() : TEXT("None");
        BlueprintData->bHasConstructionScript = Blueprint->UbergraphPages.Num() > 0;
        
        // Get component information in a simplified way
        // We'll just note that the blueprint has construction script components
        BlueprintData->Components.Add(TEXT("Blueprint contains custom components"));
        
        // Get inherited components from parent class
        if (Blueprint->GeneratedClass)
        {
            // Get components from the generated class's default object if it's an actor blueprint
            if (AActor* DefaultActor = Cast<AActor>(Blueprint->GeneratedClass->GetDefaultObject()))
            {
                TArray<UActorComponent*> TempCompList;
                DefaultActor->GetComponents(TempCompList);
            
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        ParticleData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            ParticleData->bIsFallbackThumbnail = true;
            ParticleData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            ParticleData->bIsFallbackThumbnail = false;
        }
        
        // Fill particle system specific data
        ParticleData->NumEmitters = ParticleSystem->Emitters.Num();
        
        // Calculate approximate duration - set default since we can't access emitter properties directly
        ParticleData->Duration = 5.0f; // Default duration estimate
        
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        NiagaraData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            NiagaraData->bIsFallbackThumbnail = true;
            NiagaraData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            NiagaraData->bIsFallbackThumbnail = false;
        }
        
        // Fill Niagara specific data
        NiagaraData->NumEmitters = NiagaraSystem->GetEmitterHandles().Num();
        
        // Get emitter names
        for (const FNiagaraEmitterHandle& Handle : NiagaraSystem->GetEmitterHandles())
        {
            NiagaraData->EmitterNames.Add(Handle.GetName().ToString());
        }
        
        // For GPU computation, we'll default to false since we can't easily check without internal APIs
        NiagaraData->bHasGPUComputation = false;
        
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        SequenceData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            SequenceData->bIsFallbackThumbnail = true;
            SequenceData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            SequenceData->bIsFallbackThumbnail = false;
        }
        
        // Fill sequence specific data
        UMovieScene* MovieScene = LevelSequence->GetMovieScene();
        if (MovieScene)
        {
            // Get sequence length - calculate duration from frame range and frame rate
            TRange<FFrameNumber> PlaybackRange = MovieScene->GetPlaybackRange();
            FFrameRate FrameRate = MovieScene->GetDisplayRate();
            FFrameNumber DurationFrames = PlaybackRange.GetUpperBoundValue() - PlaybackRange.GetLowerBoundValue();
            SequenceData->Duration = FrameRate.AsSeconds(FFrameTime(DurationFrames));
            
            // Get number of tracks - using GetTracks() as GetMasterTracks() is deprecated
            SequenceData->NumTracks = MovieScene->GetTracks().Num();
            
            // Get number of bound objects
            SequenceData->NumBindings = MovieScene->GetBindings().Num();
            
            // Frame rate
            SequenceData->FrameRate = FrameRate.ToPrettyText().ToString();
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
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        SoundData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            SoundData->bIsFallbackThumbnail = true;
            SoundData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            SoundData->bIsFallbackThumbnail = false;
        }
        
        // Fill sound cue specific data
        SoundData->Duration = SoundCue->GetDuration();
        SoundData->VolumeMultiplier = SoundCue->VolumeMultiplier;
        SoundData->PitchMultiplier = SoundCue->PitchMultiplier;
        
        // Check if sound is looping by looking at the first graph node
        if (SoundCue->FirstNode)
        {
            TArray<USoundNode*> SoundNodes;
            SoundCue->FirstNode->GetAllNodes(SoundNodes);
            for (USoundNode* Node : SoundNodes)
            {
                if (USoundNodeLooping* LoopingNode = Cast<USoundNodeLooping>(Node))
                {
                    SoundData->bIsLooping = true;
                    break;
                }
            }
        }
        
        ProcessedData = SoundData;
    }
    else if (ALandscape* Landscape = Cast<ALandscape>(AssetObject))
    {
        TSharedPtr<FSceneGenieLandscapeData> LandscapeData = MakeShared<FSceneGenieLandscapeData>();
        
        // Fill common data
        LandscapeData->AssetData = AssetData;
        LandscapeData->AssetName = Landscape->GetName();
        LandscapeData->AssetPath = Landscape->GetPathName();
        LandscapeData->AssetClass = Landscape->GetClass();
        LandscapeData->AssetType = ESceneGenieAssetType::Landscape;
        
        // Generate thumbnail with caching
        FString Thumbnail = GenerateAssetThumbnailWithCache(AssetData);
        LandscapeData->ThumbnailBase64 = Thumbnail;
        
        // Check if this is a fallback thumbnail
        if (Thumbnail.StartsWith(TEXT("FALLBACK:")))
        {
            LandscapeData->bIsFallbackThumbnail = true;
            LandscapeData->ThumbnailBase64 = Thumbnail.RightChop(9);
        }
        else
        {
            LandscapeData->bIsFallbackThumbnail = false;
        }
        
        // Fill landscape specific data with simplified approach for UE 5.6 compatibility
        FIntPoint LandscapeSize = Landscape->GetBoundingRect().Size();
        LandscapeData->SizeX = LandscapeSize.X;
        LandscapeData->SizeY = LandscapeSize.Y;
        LandscapeData->ComponentSizeQuads = 63; // Default component size
        
        // Get landscape components using GetLandscapeInfo()
        if (ULandscapeInfo* LandscapeInfo = Landscape->GetLandscapeInfo())
        {
            LandscapeData->NumComponents = LandscapeInfo->XYtoComponentMap.Num();
        }
        else
        {
            LandscapeData->NumComponents = 1; // Fallback
        }
        
        // Skip material layers for now - API changed significantly in UE 5.6
        LandscapeData->MaterialLayers.Add(TEXT("Default Landscape Material"));
        
        ProcessedData = LandscapeData;
    }
    // Note: Landscape assets are typically handled differently in Unreal Engine
    // For now, we'll skip landscape-specific processing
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
            
            // Get components - convert TSet to TArray
            TArray<UActorComponent*> Components;
            Actor->GetComponents(Components);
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

FString USceneGenieAssetProcessor::GenerateAssetThumbnail(const FAssetData& AssetData)
{
    // Check if asset exists
    UObject* AssetObject = AssetData.GetAsset();
    if (!AssetObject)
    {
        UE_LOG(LogTemp, Warning, TEXT("GenerateAssetThumbnail: Asset object is null for %s"), *AssetData.GetObjectPathString());
        return GenerateFallbackThumbnail(AssetData);
    }

    // Use the proper UE5 thumbnail system
    FString ThumbnailData = GenerateUE5NativeThumbnail(AssetData);
    if (!ThumbnailData.IsEmpty())
    {
        UE_LOG(LogTemp, VeryVerbose, TEXT("GenerateAssetThumbnail: Generated UE5 native thumbnail for %s"), *AssetObject->GetClass()->GetName());
        return ThumbnailData;
    }
    
    // For assets that can't be rendered with native system, use fallback
    UE_LOG(LogTemp, Log, TEXT("GenerateAssetThumbnail: Using fallback for asset type %s"), *AssetObject->GetClass()->GetName());
    return GenerateFallbackThumbnail(AssetData);
}

FString USceneGenieAssetProcessor::GenerateUE5NativeThumbnail(const FAssetData& AssetData)
{
    // The UE5 native thumbnail system is designed to work directly with Slate widgets
    // rather than providing Base64 data. The UI already uses the native system correctly.
    // For now, we'll use the fallback method for any Base64 requirements while
    // the UI thumbnails work through the native widget system.
    
    UE_LOG(LogTemp, VeryVerbose, TEXT("GenerateUE5NativeThumbnail: Using fallback for Base64 generation, native thumbnails work through UI widgets"));
    return GenerateFallbackThumbnail(AssetData);
}

// Note: ConvertThumbnailTextureToBase64 method removed as it tried to access internal APIs
// The native UE5 thumbnail system works directly with Slate widgets, not Base64 data

FString USceneGenieAssetProcessor::GenerateEngineStyleThumbnail(const FAssetData& AssetData)
{
    // For now, fallback to our working custom implementation
    // The engine's thumbnail renderer classes may not be directly accessible in UE5
    UE_LOG(LogTemp, Log, TEXT("GenerateEngineStyleThumbnail: Using custom thumbnail generation for %s"), *AssetData.GetObjectPathString());
    
    UObject* AssetObject = AssetData.GetAsset();
    if (!AssetObject)
    {
        return GenerateFallbackThumbnail(AssetData);
    }
    
    // Use our working custom renderers based on asset type
    if (UTexture2D* Texture2D = Cast<UTexture2D>(AssetObject))
    {
        return GenerateTextureDirectThumbnail(Texture2D);
    }
    else if (UStaticMesh* StaticMesh = Cast<UStaticMesh>(AssetObject))
    {
        return GenerateStaticMeshThumbnail(StaticMesh);
    }
    else if (USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(AssetObject))
    {
        return GenerateSkeletalMeshThumbnail(SkeletalMesh);
    }
    else
    {
        // For other asset types, use fallback
        return GenerateFallbackThumbnail(AssetData);
    }
}

FString USceneGenieAssetProcessor::GenerateTextureDirectThumbnail(UTexture2D* Texture)
{
    if (!Texture || !Texture->GetPlatformData())
    {
        return FString();
    }

    constexpr int32 ThumbnailSize = 128; // Smaller size like Content Browser
    
    // Get the first mip level
    if (Texture->GetPlatformData()->Mips.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("GenerateTextureDirectThumbnail: No mips available for texture"));
        return FString();
    }

    const FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
    const void* MipData = Mip.BulkData.LockReadOnly();
    
    if (!MipData)
    {
        UE_LOG(LogTemp, Warning, TEXT("GenerateTextureDirectThumbnail: Failed to lock mip data"));
        return FString();
    }

    // Get original texture dimensions
    int32 OriginalWidth = Texture->GetSurfaceWidth();
    int32 OriginalHeight = Texture->GetSurfaceHeight();
    
    // Create thumbnail data
    TArray<FColor> ThumbnailData;
    ThumbnailData.SetNum(ThumbnailSize * ThumbnailSize);

    // Improved bilinear scaling for better quality
    float XScale = (float)OriginalWidth / ThumbnailSize;
    float YScale = (float)OriginalHeight / ThumbnailSize;
    
    for (int32 Y = 0; Y < ThumbnailSize; ++Y)
    {
        for (int32 X = 0; X < ThumbnailSize; ++X)
        {
            // Calculate source coordinates with subpixel precision
            float SourceX = X * XScale;
            float SourceY = Y * YScale;
            
            // Get integer parts
            int32 X0 = FMath::FloorToInt(SourceX);
            int32 Y0 = FMath::FloorToInt(SourceY);
            int32 X1 = FMath::Min(X0 + 1, OriginalWidth - 1);
            int32 Y1 = FMath::Min(Y0 + 1, OriginalHeight - 1);
            
            // Get fractional parts
            float FracX = SourceX - X0;
            float FracY = SourceY - Y0;
            
            // Clamp coordinates
            X0 = FMath::Clamp(X0, 0, OriginalWidth - 1);
            Y0 = FMath::Clamp(Y0, 0, OriginalHeight - 1);
            
            // Get four neighboring pixels (assuming BGRA format)
            const uint8* P00 = static_cast<const uint8*>(MipData) + (Y0 * OriginalWidth + X0) * 4;
            const uint8* P10 = static_cast<const uint8*>(MipData) + (Y0 * OriginalWidth + X1) * 4;
            const uint8* P01 = static_cast<const uint8*>(MipData) + (Y1 * OriginalWidth + X0) * 4;
            const uint8* P11 = static_cast<const uint8*>(MipData) + (Y1 * OriginalWidth + X1) * 4;
            
            // Bilinear interpolation
            uint8 B = FMath::RoundToInt(
                (1 - FracX) * (1 - FracY) * P00[0] +
                FracX * (1 - FracY) * P10[0] +
                (1 - FracX) * FracY * P01[0] +
                FracX * FracY * P11[0]
            );
            uint8 G = FMath::RoundToInt(
                (1 - FracX) * (1 - FracY) * P00[1] +
                FracX * (1 - FracY) * P10[1] +
                (1 - FracX) * FracY * P01[1] +
                FracX * FracY * P11[1]
            );
            uint8 R = FMath::RoundToInt(
                (1 - FracX) * (1 - FracY) * P00[2] +
                FracX * (1 - FracY) * P10[2] +
                (1 - FracX) * FracY * P01[2] +
                FracX * FracY * P11[2]
            );
            uint8 A = FMath::RoundToInt(
                (1 - FracX) * (1 - FracY) * P00[3] +
                FracX * (1 - FracY) * P10[3] +
                (1 - FracX) * FracY * P01[3] +
                FracX * FracY * P11[3]
            );
            
            // Set pixel in thumbnail
            ThumbnailData[Y * ThumbnailSize + X] = FColor(R, G, B, A);
        }
    }

    // Unlock the mip data
    Mip.BulkData.Unlock();

    // Convert to PNG and Base64
    return ConvertPixelsToBase64(ThumbnailData, ThumbnailSize, ThumbnailSize);
}

FString USceneGenieAssetProcessor::ConvertPixelsToBase64(const TArray<FColor>& PixelData, int32 Width, int32 Height)
{
    // Convert to PNG using ImageWrapper
    IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
    TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
    
    if (!ImageWrapper.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("ConvertPixelsToBase64: Failed to create image wrapper"));
        return FString();
    }

    // Convert FColor array to BGRA byte array
    TArray<uint8> RawData;
    RawData.Reserve(PixelData.Num() * 4);
    for (const FColor& Color : PixelData)
    {
        RawData.Add(Color.B);
        RawData.Add(Color.G);
        RawData.Add(Color.R);
        RawData.Add(Color.A);
    }

    // Set raw data to image wrapper
    if (!ImageWrapper->SetRaw(RawData.GetData(), RawData.Num(), Width, Height, ERGBFormat::BGRA, 8))
    {
        UE_LOG(LogTemp, Error, TEXT("ConvertPixelsToBase64: Failed to set raw data to image wrapper"));
        return FString();
    }

    // Get compressed PNG data
    const TArray64<uint8>& CompressedData = ImageWrapper->GetCompressed();
    if (CompressedData.Num() == 0)
    {
        UE_LOG(LogTemp, Error, TEXT("ConvertPixelsToBase64: Failed to compress image data"));
        return FString();
    }
    
    // Convert TArray64 to TArray for Base64 encoding
    TArray<uint8> CompressedDataArray;
    CompressedDataArray.SetNum(CompressedData.Num());
    FMemory::Memcpy(CompressedDataArray.GetData(), CompressedData.GetData(), CompressedData.Num());
    
    // Encode to Base64
    return FBase64::Encode(CompressedDataArray);
}

FString USceneGenieAssetProcessor::GenerateStaticMeshThumbnail(UStaticMesh* StaticMesh)
{
    if (!StaticMesh)
    {
        return FString();
    }

    constexpr int32 ThumbnailSize = 256; // Match Content Browser size
    
    // Create render target
    UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>();
    if (!RenderTarget)
    {
        return FString();
    }
    
    RenderTarget->InitAutoFormat(ThumbnailSize, ThumbnailSize);
    RenderTarget->ClearColor = FLinearColor(0.2f, 0.2f, 0.25f, 1.0f); // Content Browser style background
    RenderTarget->bAutoGenerateMips = false;
    RenderTarget->SRGB = true;
    RenderTarget->UpdateResourceImmediate(true);

    // Create a temporary world for rendering
    UWorld* ThumbnailWorld = NewObject<UWorld>();
    ThumbnailWorld->WorldType = EWorldType::EditorPreview;
    ThumbnailWorld->InitializeNewWorld();

    // Create scene capture actor
    ASceneCapture2D* CaptureActor = ThumbnailWorld->SpawnActor<ASceneCapture2D>();
    if (!CaptureActor)
    {
        return FString();
    }

    // Setup capture component
    USceneCaptureComponent2D* CaptureComponent = CaptureActor->GetCaptureComponent2D();
    CaptureComponent->TextureTarget = RenderTarget;
    CaptureComponent->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    CaptureComponent->bCaptureEveryFrame = false;
    CaptureComponent->bCaptureOnMovement = false;
    CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
    CaptureComponent->ShowFlags.SetAntiAliasing(true);
    CaptureComponent->ShowFlags.SetMotionBlur(false);
    CaptureComponent->ShowFlags.SetFog(false);
    CaptureComponent->ShowFlags.SetPostProcessing(false);
    CaptureComponent->ShowFlags.SetBloom(false);
    CaptureComponent->ShowFlags.SetEyeAdaptation(false);
    CaptureComponent->ShowFlags.SetTemporalAA(false);

    // Create a primary directional light (key light)
    ADirectionalLight* KeyLight = ThumbnailWorld->SpawnActor<ADirectionalLight>();
    if (KeyLight)
    {
        KeyLight->GetLightComponent()->SetIntensity(6.0f);
        KeyLight->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.95f, 0.8f));
        KeyLight->SetActorRotation(FRotator(-30.0f, -45.0f, 0.0f));
    }

    // Create a fill light (opposite side, dimmer)
    ADirectionalLight* FillLight = ThumbnailWorld->SpawnActor<ADirectionalLight>();
    if (FillLight)
    {
        FillLight->GetLightComponent()->SetIntensity(2.5f);
        FillLight->GetLightComponent()->SetLightColor(FLinearColor(0.8f, 0.9f, 1.0f));
        FillLight->SetActorRotation(FRotator(-15.0f, 135.0f, 0.0f));
    }

    // Create a sky light for ambient lighting
    ASkyLight* SkyLight = ThumbnailWorld->SpawnActor<ASkyLight>();
    if (SkyLight)
    {
        SkyLight->GetLightComponent()->SetIntensity(1.2f);
        SkyLight->GetLightComponent()->SetLightColor(FLinearColor(0.9f, 0.95f, 1.0f));
    }

    // Create static mesh actor - DO NOT center it, keep natural position like Content Browser
    AActor* MeshActor = ThumbnailWorld->SpawnActor<AActor>();
    UStaticMeshComponent* MeshComponent = NewObject<UStaticMeshComponent>(MeshActor);
    MeshComponent->SetStaticMesh(StaticMesh);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MeshComponent->SetCastShadow(true);
    MeshComponent->SetReceivesDecals(false);
    MeshActor->SetRootComponent(MeshComponent);
    MeshComponent->RegisterComponent();
    
    // Content Browser approach: Calculate bounds after component transform
    FBoxSphereBounds Bounds = MeshComponent->CalcBounds(MeshComponent->GetComponentTransform());
    FVector Origin = Bounds.Origin;
    float Radius = Bounds.SphereRadius;
    
    // UE 5.6 orbital camera positioning for Standard 3D Assets (Static Meshes)
    // OrbitPitch: -11.25°, OrbitYaw: -157.5°
    const float OrbitPitch = -11.25f;
    const float OrbitYaw = -157.5f;
    const float TargetDistance = Radius * 1.5f;
    
    // Convert orbit angles to 3D position
    FRotator OrbitRotation(OrbitPitch, OrbitYaw, 0.0f);
    FVector OrbitDirection = OrbitRotation.Vector();
    FVector ViewLocation = Origin + (OrbitDirection * TargetDistance);
    
    // Camera looks at the bounds origin
    FRotator CameraRotation = (Origin - ViewLocation).Rotation();
    
    CaptureActor->SetActorLocation(ViewLocation);
    CaptureActor->SetActorRotation(CameraRotation);
    
    // Content Browser FOV
    CaptureComponent->FOVAngle = 30.0f;

    // Debug logging for thumbnail generation
    LogThumbnailGenerationSettings(StaticMesh->GetName(), TargetDistance, Radius, ViewLocation);

    // Capture the scene
    CaptureComponent->CaptureScene();

    // Read pixels from render target
    FTextureRenderTargetResource* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!RenderTargetResource)
    {
        return FString();
    }

    TArray<FColor> SurfaceData;
    if (!RenderTargetResource->ReadPixels(SurfaceData) || SurfaceData.Num() != ThumbnailSize * ThumbnailSize)
    {
        return FString();
    }

    // Clean up temporary world
    ThumbnailWorld->DestroyWorld(false);

    // Convert to Base64
    FString Result = ConvertPixelsToBase64(SurfaceData, ThumbnailSize, ThumbnailSize);
    
    UE_LOG(LogTemp, VeryVerbose, TEXT("GenerateStaticMeshThumbnail: Generated thumbnail for %s"), *StaticMesh->GetName());
    return Result;
}

FString USceneGenieAssetProcessor::GenerateSkeletalMeshThumbnail(USkeletalMesh* SkeletalMesh)
{
    if (!SkeletalMesh)
    {
        return FString();
    }

    constexpr int32 ThumbnailSize = 256; // Match Content Browser size
    
    // Create render target
    UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>();
    if (!RenderTarget)
    {
        return FString();
    }
    
    RenderTarget->InitAutoFormat(ThumbnailSize, ThumbnailSize);
    RenderTarget->ClearColor = FLinearColor(0.2f, 0.2f, 0.25f, 1.0f); // Content Browser style background
    RenderTarget->bAutoGenerateMips = false;
    RenderTarget->SRGB = true;
    RenderTarget->UpdateResourceImmediate(true);

    // Create a temporary world for rendering
    UWorld* ThumbnailWorld = NewObject<UWorld>();
    ThumbnailWorld->WorldType = EWorldType::EditorPreview;
    ThumbnailWorld->InitializeNewWorld();

    // Create scene capture actor
    ASceneCapture2D* CaptureActor = ThumbnailWorld->SpawnActor<ASceneCapture2D>();
    if (!CaptureActor)
    {
        return FString();
    }

    // Setup capture component
    USceneCaptureComponent2D* CaptureComponent = CaptureActor->GetCaptureComponent2D();
    CaptureComponent->TextureTarget = RenderTarget;
    CaptureComponent->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    CaptureComponent->bCaptureEveryFrame = false;
    CaptureComponent->bCaptureOnMovement = false;
    CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
    CaptureComponent->ShowFlags.SetAntiAliasing(true);
    CaptureComponent->ShowFlags.SetMotionBlur(false);
    CaptureComponent->ShowFlags.SetFog(false);
    CaptureComponent->ShowFlags.SetPostProcessing(false);
    CaptureComponent->ShowFlags.SetBloom(false);
    CaptureComponent->ShowFlags.SetEyeAdaptation(false);
    CaptureComponent->ShowFlags.SetTemporalAA(false);

    // Create a primary directional light (key light)
    ADirectionalLight* KeyLight = ThumbnailWorld->SpawnActor<ADirectionalLight>();
    if (KeyLight)
    {
        KeyLight->GetLightComponent()->SetIntensity(6.0f);
        KeyLight->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.95f, 0.8f));
        KeyLight->SetActorRotation(FRotator(-30.0f, -45.0f, 0.0f));
    }

    // Create a fill light (opposite side, dimmer)
    ADirectionalLight* FillLight = ThumbnailWorld->SpawnActor<ADirectionalLight>();
    if (FillLight)
    {
        FillLight->GetLightComponent()->SetIntensity(2.5f);
        FillLight->GetLightComponent()->SetLightColor(FLinearColor(0.8f, 0.9f, 1.0f));
        FillLight->SetActorRotation(FRotator(-15.0f, 135.0f, 0.0f));
    }

    // Create a sky light for ambient lighting
    ASkyLight* SkyLight = ThumbnailWorld->SpawnActor<ASkyLight>();
    if (SkyLight)
    {
        SkyLight->GetLightComponent()->SetIntensity(1.2f);
        SkyLight->GetLightComponent()->SetLightColor(FLinearColor(0.9f, 0.95f, 1.0f));
    }

    // Create skeletal mesh actor - DO NOT center it, keep natural position like Content Browser
    AActor* MeshActor = ThumbnailWorld->SpawnActor<AActor>();
    USkeletalMeshComponent* MeshComponent = NewObject<USkeletalMeshComponent>(MeshActor);
    MeshComponent->SetSkeletalMesh(SkeletalMesh);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MeshComponent->SetCastShadow(true);
    MeshComponent->SetReceivesDecals(false);
    MeshActor->SetRootComponent(MeshComponent);
    MeshComponent->RegisterComponent();
    
    // Content Browser approach: Calculate bounds after component transform
    FBoxSphereBounds Bounds = MeshComponent->CalcBounds(MeshComponent->GetComponentTransform());
    FVector Origin = Bounds.Origin;
    float Radius = Bounds.SphereRadius;
    
    // UE 5.6 orbital camera positioning for Standard 3D Assets (Skeletal Meshes)
    // OrbitPitch: -11.25°, OrbitYaw: -157.5°
    const float OrbitPitch = -11.25f;
    const float OrbitYaw = -157.5f;
    const float TargetDistance = Radius * 1.5f;
    
    // Convert orbit angles to 3D position
    FRotator OrbitRotation(OrbitPitch, OrbitYaw, 0.0f);
    FVector OrbitDirection = OrbitRotation.Vector();
    FVector ViewLocation = Origin + (OrbitDirection * TargetDistance);
    
    // Camera looks at the bounds origin
    FRotator CameraRotation = (Origin - ViewLocation).Rotation();
    
    CaptureActor->SetActorLocation(ViewLocation);
    CaptureActor->SetActorRotation(CameraRotation);
    
    // Content Browser FOV
    CaptureComponent->FOVAngle = 30.0f;

    // Debug logging for thumbnail generation
    LogThumbnailGenerationSettings(SkeletalMesh->GetName(), TargetDistance, Radius, ViewLocation);

    // Capture the scene
    CaptureComponent->CaptureScene();

    // Read pixels from render target
    FTextureRenderTargetResource* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!RenderTargetResource)
    {
        return FString();
    }

    TArray<FColor> SurfaceData;
    if (!RenderTargetResource->ReadPixels(SurfaceData) || SurfaceData.Num() != ThumbnailSize * ThumbnailSize)
    {
        return FString();
    }

    // Clean up temporary world
    ThumbnailWorld->DestroyWorld(false);

    // Convert to Base64
    FString Result = ConvertPixelsToBase64(SurfaceData, ThumbnailSize, ThumbnailSize);
    
    UE_LOG(LogTemp, VeryVerbose, TEXT("GenerateSkeletalMeshThumbnail: Generated thumbnail for %s"), *SkeletalMesh->GetName());
    return Result;
}

FString USceneGenieAssetProcessor::GenerateFallbackThumbnail(const FAssetData& AssetData)
{
    // Create a simple fallback thumbnail with asset type text
    constexpr uint32 ThumbnailSize = 256; // Match Content Browser size
    
    // Create render target for fallback
    UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>();
    if (!RenderTarget)
    {
        return FString();
    }
    
    RenderTarget->InitAutoFormat(ThumbnailSize, ThumbnailSize);
    RenderTarget->UpdateResourceImmediate(true);

    FTextureRenderTargetResource* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!RenderTargetResource)
    {
        return FString();
    }

    // Create canvas and draw fallback content
    FCanvas Canvas(RenderTargetResource, nullptr, FGameTime(), GMaxRHIFeatureLevel);
    
    // Fill with a subtle background color based on asset type
    FLinearColor BackgroundColor = GetAssetTypeColor(AssetData) * 0.3f; // Darker version
    Canvas.Clear(BackgroundColor);
    
    // Draw asset type symbol
    FString AssetTypeName = AssetData.AssetClassPath.GetAssetName().ToString();
    FString TypeSymbol = TEXT("?");
    
    // Use same symbols as GenerateContentBrowserThumbnail
    if (AssetTypeName.Contains(TEXT("StaticMesh"))) TypeSymbol = TEXT("SM");
    else if (AssetTypeName.Contains(TEXT("SkeletalMesh"))) TypeSymbol = TEXT("SK");
    else if (AssetTypeName.Contains(TEXT("Material"))) TypeSymbol = TEXT("M");
    else if (AssetTypeName.Contains(TEXT("Texture"))) TypeSymbol = TEXT("T");
    else if (AssetTypeName.Contains(TEXT("Blueprint"))) TypeSymbol = TEXT("BP");
    else if (AssetTypeName.Contains(TEXT("Animation"))) TypeSymbol = TEXT("A");
    else if (AssetTypeName.Contains(TEXT("Sound"))) TypeSymbol = TEXT("S");
    else if (AssetTypeName.Contains(TEXT("Particle"))) TypeSymbol = TEXT("P");
    else if (AssetTypeName.Contains(TEXT("Niagara"))) TypeSymbol = TEXT("N");
    else if (AssetTypeName.Contains(TEXT("LevelSequence"))) TypeSymbol = TEXT("LS");
    else if (AssetTypeName.Contains(TEXT("Landscape"))) TypeSymbol = TEXT("L");
    
    // Draw text on canvas
    const UFont* Font = GEngine->GetMediumFont();
    if (Font)
    {
        // Center the text
        float TextWidth = Font->GetStringSize(*TypeSymbol) * 1.0f;
        float TextHeight = Font->GetStringHeightSize(*TypeSymbol) * 1.0f;
        FVector2D TextPos((ThumbnailSize - TextWidth) * 0.5f, (ThumbnailSize - TextHeight) * 0.5f);
        
        FCanvasTextItem TextItem(TextPos, FText::FromString(TypeSymbol), Font, FLinearColor::White);
        TextItem.EnableShadow(FLinearColor::Black);
        TextItem.Scale = FVector2D(1.0f, 1.0f);
        Canvas.DrawItem(TextItem);
    }
    
    Canvas.Flush_GameThread();

    // Convert to Base64 (same process as main function)
    TArray<FColor> SurfaceData;
    if (!RenderTargetResource->ReadPixels(SurfaceData) || SurfaceData.Num() != ThumbnailSize * ThumbnailSize)
    {
        return FString();
    }

    IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName("ImageWrapper"));
    TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
    
    if (!ImageWrapper.IsValid())
    {
        return FString();
    }

    TArray<uint8> RawData;
    RawData.Reserve(SurfaceData.Num() * 4);
    for (const FColor& Color : SurfaceData)
    {
        RawData.Add(Color.B);
        RawData.Add(Color.G);
        RawData.Add(Color.R);
        RawData.Add(Color.A);
    }

    if (!ImageWrapper->SetRaw(RawData.GetData(), RawData.Num(), ThumbnailSize, ThumbnailSize, ERGBFormat::BGRA, 8))
    {
        return FString();
    }

    const TArray64<uint8>& CompressedData = ImageWrapper->GetCompressed();
    if (CompressedData.Num() == 0)
    {
        return FString();
    }
    
    TArray<uint8> CompressedDataArray;
    CompressedDataArray.SetNum(CompressedData.Num());
    FMemory::Memcpy(CompressedDataArray.GetData(), CompressedData.GetData(), CompressedData.Num());
    
    UE_LOG(LogTemp, Log, TEXT("GenerateFallbackThumbnail: Generated fallback thumbnail for %s"), *AssetData.GetObjectPathString());
    
    // Add a unique marker to identify fallback thumbnails
    // This marker will be checked when processing assets to set bIsFallbackThumbnail
    FString Base64Data = FBase64::Encode(CompressedDataArray);
    return FString(TEXT("FALLBACK:")) + Base64Data;
}

FLinearColor USceneGenieAssetProcessor::GetAssetTypeColor(const FAssetData& AssetData)
{
    // Return different colors based on asset type for visual distinction
    FString AssetTypeName = AssetData.AssetClassPath.GetAssetName().ToString();
    
    if (AssetTypeName.Contains(TEXT("StaticMesh")))
    {
        return FLinearColor(0.2f, 0.4f, 0.8f, 1.0f); // Blue
    }
    else if (AssetTypeName.Contains(TEXT("SkeletalMesh")))
    {
        return FLinearColor(0.8f, 0.4f, 0.2f, 1.0f); // Orange
    }
    else if (AssetTypeName.Contains(TEXT("Texture")))
    {
        return FLinearColor(0.4f, 0.8f, 0.2f, 1.0f); // Green
    }
    else if (AssetTypeName.Contains(TEXT("Material")))
    {
        return FLinearColor(0.8f, 0.2f, 0.8f, 1.0f); // Magenta
    }
    else if (AssetTypeName.Contains(TEXT("Blueprint")))
    {
        return FLinearColor(0.2f, 0.8f, 0.8f, 1.0f); // Cyan
    }
    else if (AssetTypeName.Contains(TEXT("Animation")))
    {
        return FLinearColor(0.8f, 0.8f, 0.2f, 1.0f); // Yellow
    }
    else
    {
        return FLinearColor(0.4f, 0.4f, 0.4f, 1.0f); // Gray for unknown types
    }
}

void USceneGenieAssetProcessor::LogThumbnailGenerationSettings(const FString& AssetName, float TargetDistance, float Radius, const FVector& ViewLocation)
{
    UE_LOG(LogTemp, Log, TEXT("ThumbnailGen [%s]: Radius=%.2f, TargetDistance=%.2f, ViewLoc=(%.1f,%.1f,%.1f)"), 
        *AssetName, Radius, TargetDistance, ViewLocation.X, ViewLocation.Y, ViewLocation.Z);
}

// ========================================
// THUMBNAIL CACHE IMPLEMENTATION
// ========================================

void USceneGenieAssetProcessor::InitializeThumbnailCache()
{
    if (bCacheInitialized)
    {
        return;
    }
    
    // Clear any existing cache
    ThumbnailCache.Empty();
    
    // Set up asset registry delegate to monitor asset changes
    if (FAssetRegistryModule* AssetRegistryModule = FModuleManager::GetModulePtr<FAssetRegistryModule>("AssetRegistry"))
    {
        IAssetRegistry& AssetRegistry = AssetRegistryModule->Get();
        
        // Register delegates for asset changes
        AssetRegistry.OnAssetRemoved().AddLambda([](const FAssetData& AssetData)
        {
            RemoveAssetFromCache(AssetData.GetObjectPathString());
        });
        
        AssetRegistry.OnAssetUpdated().AddLambda([](const FAssetData& AssetData)
        {
            // Remove from cache when asset is updated so it regenerates
            RemoveAssetFromCache(AssetData.GetObjectPathString());
        });
    }
    
    bCacheInitialized = true;
    UE_LOG(LogTemp, Log, TEXT("ThumbnailCache: Initialized with MaxSize=%d, ExpirationMinutes=%.1f"), MaxCacheSize, CacheExpirationMinutes);
}

FString USceneGenieAssetProcessor::GenerateAssetThumbnailWithCache(const FAssetData& AssetData)
{
    InitializeThumbnailCache();
    
    FString AssetPath = AssetData.GetObjectPathString();
    
    // Check if thumbnail exists in cache
    if (FThumbnailCacheEntry* CacheEntry = ThumbnailCache.Find(AssetPath))
    {
        // Check if cache entry is still valid
        if (!CacheEntry->IsExpired(CacheExpirationMinutes))
        {
            CacheEntry->UpdateAccess();
            UE_LOG(LogTemp, VeryVerbose, TEXT("ThumbnailCache: Cache HIT for %s"), *AssetPath);
            return CacheEntry->ThumbnailBase64;
        }
        else
        {
            // Remove expired entry
            ThumbnailCache.Remove(AssetPath);
            UE_LOG(LogTemp, VeryVerbose, TEXT("ThumbnailCache: Expired entry removed for %s"), *AssetPath);
        }
    }
    
    UE_LOG(LogTemp, VeryVerbose, TEXT("ThumbnailCache: Cache MISS for %s"), *AssetPath);
    
    // Generate new thumbnail
    FString NewThumbnail = GenerateAssetThumbnail(AssetData);
    
    // Add to cache if generation was successful
    if (!NewThumbnail.IsEmpty())
    {
        // Validate cache size before adding
        ValidateCacheSize();
        
        // Add to cache
        ThumbnailCache.Add(AssetPath, FThumbnailCacheEntry(NewThumbnail));
        UE_LOG(LogTemp, VeryVerbose, TEXT("ThumbnailCache: Added to cache %s (Size: %d)"), *AssetPath, ThumbnailCache.Num());
    }
    
    return NewThumbnail;
}

void USceneGenieAssetProcessor::ClearThumbnailCache()
{
    int32 ClearedCount = ThumbnailCache.Num();
    ThumbnailCache.Empty();
    UE_LOG(LogTemp, Log, TEXT("ThumbnailCache: Cleared %d entries"), ClearedCount);
}

void USceneGenieAssetProcessor::CleanupExpiredCache()
{
    TArray<FString> ExpiredKeys;
    
    for (const auto& CachePair : ThumbnailCache)
    {
        if (CachePair.Value.IsExpired(CacheExpirationMinutes))
        {
            ExpiredKeys.Add(CachePair.Key);
        }
    }
    
    for (const FString& ExpiredKey : ExpiredKeys)
    {
        ThumbnailCache.Remove(ExpiredKey);
    }
    
    if (ExpiredKeys.Num() > 0)
    {
        UE_LOG(LogTemp, Log, TEXT("ThumbnailCache: Cleaned up %d expired entries"), ExpiredKeys.Num());
    }
}

void USceneGenieAssetProcessor::RemoveAssetFromCache(const FString& AssetPath)
{
    if (ThumbnailCache.Remove(AssetPath) > 0)
    {
        UE_LOG(LogTemp, VeryVerbose, TEXT("ThumbnailCache: Removed %s from cache"), *AssetPath);
    }
}

void USceneGenieAssetProcessor::SetCacheSettings(int32 InMaxCacheSize, float InCacheExpirationMinutes)
{
    MaxCacheSize = FMath::Max(1, InMaxCacheSize);
    CacheExpirationMinutes = FMath::Max(1.0f, InCacheExpirationMinutes);
    
    UE_LOG(LogTemp, Log, TEXT("ThumbnailCache: Settings updated - MaxSize=%d, ExpirationMinutes=%.1f"), MaxCacheSize, CacheExpirationMinutes);
    
    // Validate current cache size with new settings
    ValidateCacheSize();
}

void USceneGenieAssetProcessor::EvictLeastRecentlyUsed()
{
    if (ThumbnailCache.Num() <= MaxCacheSize)
    {
        return;
    }
    
    // Find least recently used entries
    TArray<TPair<FString, FDateTime>> AccessTimes;
    for (const auto& CachePair : ThumbnailCache)
    {
        AccessTimes.Add(TPair<FString, FDateTime>(CachePair.Key, CachePair.Value.LastAccessTime));
    }
    
    // Sort by access time (oldest first)
    AccessTimes.Sort([](const TPair<FString, FDateTime>& A, const TPair<FString, FDateTime>& B)
    {
        return A.Value < B.Value;
    });
    
    // Remove oldest entries until we're within limit
    int32 EntriesToRemove = ThumbnailCache.Num() - MaxCacheSize;
    for (int32 i = 0; i < EntriesToRemove && i < AccessTimes.Num(); ++i)
    {
        ThumbnailCache.Remove(AccessTimes[i].Key);
    }
    
    UE_LOG(LogTemp, Log, TEXT("ThumbnailCache: Evicted %d LRU entries"), EntriesToRemove);
}

void USceneGenieAssetProcessor::ValidateCacheSize()
{
    // Clean up expired entries first
    CleanupExpiredCache();
    
    // Then evict LRU if still over limit
    if (ThumbnailCache.Num() > MaxCacheSize)
    {
        EvictLeastRecentlyUsed();
    }
}

// ========================================
// THUMBNAIL CACHE IMPLEMENTATION
// ========================================