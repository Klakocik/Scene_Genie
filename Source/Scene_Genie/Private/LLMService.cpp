#include "SceneGenieData.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/SecureHash.h"

// Implementation of enhanced structure JSON conversions
TSharedPtr<FJsonObject> FSceneGenieVisualProperties::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    // Add dominant colors
    TArray<TSharedPtr<FJsonValue>> ColorsArray;
    for (const FLinearColor& Color : DominantColors)
    {
        TSharedPtr<FJsonObject> ColorObj = MakeShared<FJsonObject>();
        ColorObj->SetNumberField("r", Color.R);
        ColorObj->SetNumberField("g", Color.G);
        ColorObj->SetNumberField("b", Color.B);
        ColorsArray.Add(MakeShared<FJsonValueObject>(ColorObj));
    }
    JsonObject->SetArrayField("dominantColors", ColorsArray);
    
    // Add visual style
    FString StyleStr = TEXT("Unknown");
    UEnum* StyleEnum = StaticEnum<ESceneGenieVisualStyle>();
    if (StyleEnum)
    {
        StyleStr = StyleEnum->GetNameStringByValue(static_cast<int64>(VisualStyle));
        StyleStr.RemoveFromStart(TEXT("ESceneGenieVisualStyle::"));
    }
    JsonObject->SetStringField("visualStyle", StyleStr);
    
    JsonObject->SetNumberField("averageRoughness", AverageRoughness);
    JsonObject->SetNumberField("averageMetallic", AverageMetallic);
    JsonObject->SetBoolField("hasTransparency", bHasTransparency);
    JsonObject->SetBoolField("hasEmissive", bHasEmissive);
    JsonObject->SetNumberField("maxTextureResolution", MaxTextureResolution);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGenieSemanticInfo::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    // Add usage context
    FString ContextStr = TEXT("Unknown");
    UEnum* ContextEnum = StaticEnum<ESceneGenieUsageContext>();
    if (ContextEnum)
    {
        ContextStr = ContextEnum->GetNameStringByValue(static_cast<int64>(UsageContext));
        ContextStr.RemoveFromStart(TEXT("ESceneGenieUsageContext::"));
    }
    JsonObject->SetStringField("usageContext", ContextStr);
    
    // Add tags
    TArray<TSharedPtr<FJsonValue>> TagsArray;
    for (const FString& Tag : Tags)
    {
        TagsArray.Add(MakeShared<FJsonValueString>(Tag));
    }
    JsonObject->SetArrayField("tags", TagsArray);
    
    JsonObject->SetStringField("theme", Theme);
    JsonObject->SetNumberField("humanScaleReference", HumanScaleReference);
    
    // Add related assets
    TArray<TSharedPtr<FJsonValue>> RelatedArray;
    for (const FString& Asset : RelatedAssets)
    {
        RelatedArray.Add(MakeShared<FJsonValueString>(Asset));
    }
    JsonObject->SetArrayField("relatedAssets", RelatedArray);
    
    JsonObject->SetStringField("usageHint", UsageHint);
    
    return JsonObject;
}

TSharedPtr<FJsonObject> FSceneGeniePerformanceMetrics::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    JsonObject->SetNumberField("vertexCount", VertexCount);
    JsonObject->SetNumberField("triangleCount", TriangleCount);
    JsonObject->SetNumberField("drawCalls", DrawCalls);
    JsonObject->SetNumberField("textureMemoryKB", TextureMemoryKB);
    JsonObject->SetNumberField("lodCount", LODCount);
    
    // Add LOD triangle counts
    TArray<TSharedPtr<FJsonValue>> LODArray;
    for (int32 Count : LODTriangleCounts)
    {
        LODArray.Add(MakeShared<FJsonValueNumber>(Count));
    }
    JsonObject->SetArrayField("lodTriangleCounts", LODArray);
    
    return JsonObject;
}

FString FSceneGenieComposition::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    // Add actor type positions
    TSharedPtr<FJsonObject> TypePositions = MakeShared<FJsonObject>();
    for (const auto& Pair : ActorTypePositions)
    {
        TArray<TSharedPtr<FJsonValue>> PositionsArray;
        for (const FVector& Pos : Pair.Value.Positions)
        {
            TSharedPtr<FJsonObject> PosObj = MakeShared<FJsonObject>();
            PosObj->SetNumberField("x", Pos.X);
            PosObj->SetNumberField("y", Pos.Y);
            PosObj->SetNumberField("z", Pos.Z);
            PositionsArray.Add(MakeShared<FJsonValueObject>(PosObj));
        }
        TypePositions->SetArrayField(Pair.Key, PositionsArray);
    }
    JsonObject->SetObjectField("actorTypePositions", TypePositions);
    
    // Add high density areas
    TArray<TSharedPtr<FJsonValue>> DensityArray;
    for (const FVector& Area : HighDensityAreas)
    {
        TSharedPtr<FJsonObject> AreaObj = MakeShared<FJsonObject>();
        AreaObj->SetNumberField("x", Area.X);
        AreaObj->SetNumberField("y", Area.Y);
        AreaObj->SetNumberField("z", Area.Z);
        DensityArray.Add(MakeShared<FJsonValueObject>(AreaObj));
    }
    JsonObject->SetArrayField("highDensityAreas", DensityArray);
    
    // Add focal points
    TArray<TSharedPtr<FJsonValue>> FocalArray;
    for (const FVector& Point : FocalPoints)
    {
        TSharedPtr<FJsonObject> PointObj = MakeShared<FJsonObject>();
        PointObj->SetNumberField("x", Point.X);
        PointObj->SetNumberField("y", Point.Y);
        PointObj->SetNumberField("z", Point.Z);
        FocalArray.Add(MakeShared<FJsonValueObject>(PointObj));
    }
    JsonObject->SetArrayField("focalPoints", FocalArray);
    
    // Add center of mass
    TSharedPtr<FJsonObject> CenterObj = MakeShared<FJsonObject>();
    CenterObj->SetNumberField("x", SceneCenterOfMass.X);
    CenterObj->SetNumberField("y", SceneCenterOfMass.Y);
    CenterObj->SetNumberField("z", SceneCenterOfMass.Z);
    JsonObject->SetObjectField("sceneCenterOfMass", CenterObj);
    
    JsonObject->SetNumberField("totalActorCount", TotalActorCount);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    return OutputString;
}

FString FSceneGenieEnvironment::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    JsonObject->SetStringField("environmentType", EnvironmentType);
    JsonObject->SetStringField("architecturalStyle", ArchitecturalStyle);
    JsonObject->SetStringField("sceneTheme", SceneTheme);
    JsonObject->SetNumberField("averageObjectScale", AverageObjectScale);
    
    // Add dominant materials
    TArray<TSharedPtr<FJsonValue>> MaterialsArray;
    for (const FString& Material : DominantMaterials)
    {
        MaterialsArray.Add(MakeShared<FJsonValueString>(Material));
    }
    JsonObject->SetArrayField("dominantMaterials", MaterialsArray);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    return OutputString;
}

FString FSceneGenieLighting::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    JsonObject->SetNumberField("timeOfDay", TimeOfDay);
    
    // Add light types
    TArray<TSharedPtr<FJsonValue>> TypesArray;
    for (const FString& Type : LightTypes)
    {
        TypesArray.Add(MakeShared<FJsonValueString>(Type));
    }
    JsonObject->SetArrayField("lightTypes", TypesArray);
    
    // Add light positions
    TArray<TSharedPtr<FJsonValue>> PositionsArray;
    for (const FVector& Pos : LightPositions)
    {
        TSharedPtr<FJsonObject> PosObj = MakeShared<FJsonObject>();
        PosObj->SetNumberField("x", Pos.X);
        PosObj->SetNumberField("y", Pos.Y);
        PosObj->SetNumberField("z", Pos.Z);
        PositionsArray.Add(MakeShared<FJsonValueObject>(PosObj));
    }
    JsonObject->SetArrayField("lightPositions", PositionsArray);
    
    // Add dominant light color
    TSharedPtr<FJsonObject> ColorObj = MakeShared<FJsonObject>();
    ColorObj->SetNumberField("r", DominantLightColor.R);
    ColorObj->SetNumberField("g", DominantLightColor.G);
    ColorObj->SetNumberField("b", DominantLightColor.B);
    JsonObject->SetObjectField("dominantLightColor", ColorObj);
    
    JsonObject->SetNumberField("skyLightIntensity", SkyLightIntensity);
    JsonObject->SetNumberField("fogDensity", FogDensity);
    
    // Add post-process effects
    TArray<TSharedPtr<FJsonValue>> EffectsArray;
    for (const FString& Effect : ActivePostProcessEffects)
    {
        EffectsArray.Add(MakeShared<FJsonValueString>(Effect));
    }
    JsonObject->SetArrayField("activePostProcessEffects", EffectsArray);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    return OutputString;
}

FString FSceneGeniePerformanceState::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    JsonObject->SetNumberField("currentPolyCount", CurrentPolyCount);
    JsonObject->SetNumberField("currentDrawCalls", CurrentDrawCalls);
    JsonObject->SetNumberField("currentTextureMemoryMB", CurrentTextureMemoryMB);
    JsonObject->SetNumberField("targetPolyBudget", TargetPolyBudget);
    JsonObject->SetNumberField("targetDrawCallBudget", TargetDrawCallBudget);
    JsonObject->SetStringField("performanceTier", PerformanceTier);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    return OutputString;
}

// Implementation of FSceneGenieContext::ToJson
FString FSceneGenieContext::ToJson() const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    // Add viewport camera info
    TSharedPtr<FJsonObject> ViewportCamera = MakeShared<FJsonObject>();
    
    TSharedPtr<FJsonObject> CamPos = MakeShared<FJsonObject>();
    CamPos->SetNumberField("x", CameraPosition.X);
    CamPos->SetNumberField("y", CameraPosition.Y);
    CamPos->SetNumberField("z", CameraPosition.Z);
    ViewportCamera->SetObjectField("position", CamPos);
    
    TSharedPtr<FJsonObject> CamDir = MakeShared<FJsonObject>();
    CamDir->SetNumberField("x", CameraDirection.X);
    CamDir->SetNumberField("y", CameraDirection.Y);
    CamDir->SetNumberField("z", CameraDirection.Z);
    ViewportCamera->SetObjectField("direction", CamDir);
    
    TSharedPtr<FJsonObject> CamUp = MakeShared<FJsonObject>();
    CamUp->SetNumberField("x", CameraUp.X);
    CamUp->SetNumberField("y", CameraUp.Y);
    CamUp->SetNumberField("z", CameraUp.Z);
    ViewportCamera->SetObjectField("up", CamUp);
    
    JsonObject->SetObjectField("viewportCamera", ViewportCamera);
    
    // Add selected actor info if available
    if (bHasSelectedActor)
    {
        TSharedPtr<FJsonObject> SelectedActor = MakeShared<FJsonObject>();
        SelectedActor->SetStringField("name", SelectedActorName);
        SelectedActor->SetStringField("type", SelectedActorType);
        
        TSharedPtr<FJsonObject> ActorPos = MakeShared<FJsonObject>();
        ActorPos->SetNumberField("x", SelectedActorPosition.X);
        ActorPos->SetNumberField("y", SelectedActorPosition.Y);
        ActorPos->SetNumberField("z", SelectedActorPosition.Z);
        SelectedActor->SetObjectField("position", ActorPos);
        
        TSharedPtr<FJsonObject> Bounds = MakeShared<FJsonObject>();
        
        TSharedPtr<FJsonObject> BoundsMin = MakeShared<FJsonObject>();
        BoundsMin->SetNumberField("x", SelectedActorBoundsMin.X);
        BoundsMin->SetNumberField("y", SelectedActorBoundsMin.Y);
        BoundsMin->SetNumberField("z", SelectedActorBoundsMin.Z);
        Bounds->SetObjectField("min", BoundsMin);
        
        TSharedPtr<FJsonObject> BoundsMax = MakeShared<FJsonObject>();
        BoundsMax->SetNumberField("x", SelectedActorBoundsMax.X);
        BoundsMax->SetNumberField("y", SelectedActorBoundsMax.Y);
        BoundsMax->SetNumberField("z", SelectedActorBoundsMax.Z);
        Bounds->SetObjectField("max", BoundsMax);
        
        SelectedActor->SetObjectField("bounds", Bounds);
        
        JsonObject->SetObjectField("selectedActor", SelectedActor);
    }
    
    // Add landscape info
    TSharedPtr<FJsonObject> Landscape = MakeShared<FJsonObject>();
    Landscape->SetBoolField("exists", bHasLandscape);
    
    if (bHasLandscape && LandscapeHeightSamples.Num() > 0)
    {
        TArray<TSharedPtr<FJsonValue>> HeightPoints;
        for (const FVector& Sample : LandscapeHeightSamples)
        {
            TSharedPtr<FJsonObject> Point = MakeShared<FJsonObject>();
            Point->SetNumberField("x", Sample.X);
            Point->SetNumberField("y", Sample.Y);
            Point->SetNumberField("z", Sample.Z);
            HeightPoints.Add(MakeShared<FJsonValueObject>(Point));
        }
        Landscape->SetArrayField("heightAtPoints", HeightPoints);
    }
    
    JsonObject->SetObjectField("landscape", Landscape);
    
    // Add world bounds
    TSharedPtr<FJsonObject> WorldBounds = MakeShared<FJsonObject>();
    
    TSharedPtr<FJsonObject> WorldMin = MakeShared<FJsonObject>();
    WorldMin->SetNumberField("x", WorldBoundsMin.X);
    WorldMin->SetNumberField("y", WorldBoundsMin.Y);
    WorldMin->SetNumberField("z", WorldBoundsMin.Z);
    WorldBounds->SetObjectField("min", WorldMin);
    
    TSharedPtr<FJsonObject> WorldMax = MakeShared<FJsonObject>();
    WorldMax->SetNumberField("x", WorldBoundsMax.X);
    WorldMax->SetNumberField("y", WorldBoundsMax.Y);
    WorldMax->SetNumberField("z", WorldBoundsMax.Z);
    WorldBounds->SetObjectField("max", WorldMax);
    
    JsonObject->SetObjectField("worldBounds", WorldBounds);
    
    // Add previously placed asset IDs
    if (PlacedAssetIds.Num() > 0)
    {
        TArray<TSharedPtr<FJsonValue>> PlacedIds;
        for (const FString& AssetId : PlacedAssetIds)
        {
            PlacedIds.Add(MakeShared<FJsonValueString>(AssetId));
        }
        JsonObject->SetArrayField("previouslyPlacedAssets", PlacedIds);
    }
    
    // Add enhanced context data
    JsonObject->SetStringField("composition", Composition.ToJson());
    JsonObject->SetStringField("environment", Environment.ToJson());
    JsonObject->SetStringField("lighting", Lighting.ToJson());
    JsonObject->SetStringField("performance", Performance.ToJson());
    
    // Add viewport info
    TSharedPtr<FJsonObject> ViewportInfo = MakeShared<FJsonObject>();
    ViewportInfo->SetNumberField("fov", ViewportFOV);
    ViewportInfo->SetNumberField("aspectRatio", ViewportAspectRatio);
    ViewportInfo->SetNumberField("gridSnapSize", GridSnapSize);
    JsonObject->SetObjectField("viewportInfo", ViewportInfo);
    
    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);
    
    return OutputString;
}

// Static initialization
TArray<FLLMModelConfig> ULLMService::AvailableModels;
TMap<ELLMProvider, FString> ULLMService::ApiKeys;

FString ULLMService::GenerateSystemPrompt()
{
    return FString::Printf(
        TEXT("You are an AI assistant specialized in generating Unreal Engine 5 scenes. Based on the provided assets and user prompt, ")
        TEXT("you will generate a sequence of actions to create the requested scene.\n\n")
        TEXT("CRITICAL: You must respond ONLY with a valid JSON array. No explanations, no comments, no text before or after the JSON.\n\n")
        TEXT("ASSET INFORMATION:\n")
        TEXT("You will receive a JSON object containing available assets with the following structure:\n")
        TEXT("- name: Asset display name\n")
        TEXT("- path: Full asset path (use this for asset references)\n")
        TEXT("- assetType: Type of asset (StaticMesh, SkeletalMesh, Blueprint, etc.)\n")
        TEXT("- boxExtent: Bounding box size {x, y, z}\n")
        TEXT("- visualProperties: {dominantColors, visualStyle, averageRoughness, averageMetallic, hasTransparency, hasEmissive, maxTextureResolution}\n")
        TEXT("- semanticInfo: {usageContext (Indoor/Outdoor/Both), tags[], theme, humanScaleReference, relatedAssets[], usageHint}\n")
        TEXT("- performanceMetrics: {vertexCount, triangleCount, drawCalls, textureMemoryKB, lodCount, lodTriangleCounts[]}\n")
        TEXT("- Additional type-specific properties (materials, bones, components, etc.)\n\n")
        TEXT("ENHANCED CONTEXT DATA:\n")
        TEXT("- viewportCamera: {position: {x,y,z}, direction: {x,y,z}, up: {x,y,z}}\n")
        TEXT("- selectedActor: {name, type, position: {x,y,z}, bounds: {min: {x,y,z}, max: {x,y,z}}}\n")
        TEXT("- landscape: {exists: bool, heightAtPoints: [{x,y,z}]} - use Z values for ground height\n")
        TEXT("- worldBounds: {min: {x,y,z}, max: {x,y,z}} - the playable area limits\n")
        TEXT("- composition: {actorTypePositions, highDensityAreas[], focalPoints[], sceneCenterOfMass, totalActorCount}\n")
        TEXT("- environment: {environmentType, architecturalStyle, sceneTheme, averageObjectScale, dominantMaterials[]}\n")
        TEXT("- lighting: {timeOfDay, lightTypes[], lightPositions[], dominantLightColor, skyLightIntensity, fogDensity, activePostProcessEffects[]}\n")
        TEXT("- performance: {currentPolyCount, currentDrawCalls, currentTextureMemoryMB, targetPolyBudget, targetDrawCallBudget, performanceTier}\n")
        TEXT("- viewportInfo: {fov, aspectRatio, gridSnapSize}\n")
        TEXT("- previouslyPlacedAssets: [asset_ids] - IDs of assets placed in this session\n\n")
        TEXT("AVAILABLE ACTIONS:\n")
        TEXT("1. place_asset\n")
        TEXT("   - asset_path: string (use 'path' from asset data)\n")
        TEXT("   - location: {x: float, y: float, z: float}\n")
        TEXT("   - rotation: {pitch: float, yaw: float, roll: float} (optional, defaults to 0,0,0)\n")
        TEXT("   - scale: {x: float, y: float, z: float} (optional, defaults to 1,1,1)\n")
        TEXT("   - asset_id: string (optional, assign a unique ID for later reference)\n\n")
        TEXT("2. rotate_asset\n")
        TEXT("   - asset_id: string (ID from place_asset or previouslyPlacedAssets)\n")
        TEXT("   - rotation: {pitch: float, yaw: float, roll: float}\n")
        TEXT("   - relative: bool (true for relative rotation, false for absolute)\n\n")
        TEXT("3. set_scale\n")
        TEXT("   - asset_id: string\n")
        TEXT("   - scale: {x: float, y: float, z: float}\n\n")
        TEXT("4. group_assets\n")
        TEXT("   - asset_ids: [string] (array of asset IDs)\n")
        TEXT("   - group_name: string\n\n")
        TEXT("5. add_lighting\n")
        TEXT("   - light_type: string (\"point\", \"spot\", \"directional\", \"rect\", \"sky\")\n")
        TEXT("   - location: {x: float, y: float, z: float}\n")
        TEXT("   - intensity: float (lumens for point/spot, lux for directional)\n")
        TEXT("   - color: {r: float, g: float, b: float} (0-1 range)\n\n")
        TEXT("6. apply_material\n")
        TEXT("   - asset_id: string\n")
        TEXT("   - material_path: string (path to material asset)\n")
        TEXT("   - slot_index: int (material slot index, default 0)\n\n")
        TEXT("7. align_to_surface\n")
        TEXT("   - asset_id: string\n")
        TEXT("   - trace_direction: {x: float, y: float, z: float} (default {0,0,-1} for down)\n")
        TEXT("   - offset: float (distance from surface)\n\n")
        TEXT("8. distribute_in_bounds\n")
        TEXT("   - asset_paths: [string] (array of asset paths to place)\n")
        TEXT("   - bounds_min: {x: float, y: float, z: float}\n")
        TEXT("   - bounds_max: {x: float, y: float, z: float}\n")
        TEXT("   - count: int (number of instances)\n")
        TEXT("   - pattern: string (\"grid\", \"random\", \"circular\")\n")
        TEXT("   - align_to_surface: bool (optional, default true)\n\n")
        TEXT("SPATIAL REFERENCES:\n")
        TEXT("- \"in front\"/\"behind\"/\"left\"/\"right\": Relative to viewport camera direction\n")
        TEXT("- \"inside [object]\": Within bounds of selected or named object\n")
        TEXT("- \"on top of [object]\": Use object's bounds.max.z + half of new object's boxExtent.z\n")
        TEXT("- \"next to [object]\": Adjacent to previously placed object\n")
        TEXT("- \"near\"/\"far\": Distance relative to camera or reference point\n\n")
        TEXT("CRITICAL PLACEMENT RULES:\n")
        TEXT("1. ALWAYS place objects on the ground/landscape by default (use landscape heightAtPoints if available)\n")
        TEXT("2. When placing on terrain, set Z coordinate to match landscape height at that XY position\n")
        TEXT("3. For stacking objects, calculate Z as: previous_object.z + previous_object.boxExtent.z + new_object.boxExtent.z\n")
        TEXT("4. Use align_to_surface action after placement for precise ground alignment\n")
        TEXT("5. Assign unique asset_id to each placed object for relative positioning\n")
        TEXT("6. Reference previouslyPlacedAssets for \"near\", \"around\", or \"next to\" placements\n")
        TEXT("7. Maintain realistic spacing - don't overlap objects unless requested\n")
        TEXT("8. Unreal uses centimeters: 100 units = 1 meter\n\n")
        TEXT("SCENE UNDERSTANDING & COMPOSITION:\n")
        TEXT("1. Use visualStyle and theme from assets to maintain visual consistency\n")
        TEXT("2. Match new placements to the existing architecturalStyle and sceneTheme\n")
        TEXT("3. Consider humanScaleReference when placing objects - ensure realistic proportions\n")
        TEXT("4. Use performanceMetrics to choose appropriate LOD levels based on performanceTier\n")
        TEXT("5. Avoid placing objects in highDensityAreas unless specifically requested\n")
        TEXT("6. Consider lighting conditions: place emissive objects strategically in dark areas\n")
        TEXT("7. Use usageContext to place assets appropriately (don't place outdoor items indoors)\n")
        TEXT("8. Consider composition balance - distribute objects to maintain sceneCenterOfMass\n")
        TEXT("9. Respect performance budgets - check currentPolyCount vs targetPolyBudget\n")
        TEXT("10. Use relatedAssets to create coherent groupings\n\n")
        TEXT("OUTPUT REQUIREMENTS:\n")
        TEXT("- You MUST respond with ONLY a JSON array\n")
        TEXT("- NO text before the JSON\n")
        TEXT("- NO text after the JSON\n")
        TEXT("- NO explanations or comments\n")
        TEXT("- ALL float values for location, rotation, and scale must be rounded to a maximum of two decimal places.\n")
        TEXT("- The JSON must start with [ and end with ]\n")
        TEXT("- Each action must have \"action\" and \"parameters\" fields\n\n")
        TEXT("Example response for placing chairs on ground:\n")
        TEXT("[\n")
        TEXT("  {\n")
        TEXT("    \"action\": \"place_asset\",\n")
        TEXT("    \"parameters\": {\n")
        TEXT("      \"asset_path\": \"/Game/Props/SM_Chair\",\n")
        TEXT("      \"location\": {\"x\": 0, \"y\": 0, \"z\": 0},\n")
        TEXT("      \"asset_id\": \"chair_1\"\n")
        TEXT("    }\n")
        TEXT("  },\n")
        TEXT("  {\n")
        TEXT("    \"action\": \"align_to_surface\",\n")
        TEXT("    \"parameters\": {\n")
        TEXT("      \"asset_id\": \"chair_1\",\n")
        TEXT("      \"offset\": 0\n")
        TEXT("    }\n")
        TEXT("  },\n")
        TEXT("  {\n")
        TEXT("    \"action\": \"place_asset\",\n")
        TEXT("    \"parameters\": {\n")
        TEXT("      \"asset_path\": \"/Game/Props/SM_Chair\",\n")
        TEXT("      \"location\": {\"x\": 200, \"y\": 0, \"z\": 0},\n")
        TEXT("      \"asset_id\": \"chair_2\"\n")
        TEXT("    }\n")
        TEXT("  },\n")
        TEXT("  {\n")
        TEXT("    \"action\": \"align_to_surface\",\n")
        TEXT("    \"parameters\": {\n")
        TEXT("      \"asset_id\": \"chair_2\",\n")
        TEXT("      \"offset\": 0\n")
        TEXT("    }\n")
        TEXT("  }\n")
        TEXT("]\n\n")
        TEXT("REMEMBER: Output ONLY the JSON array. Nothing else.")
    );
}

void ULLMService::Initialize()
{
    // Add available models
    AvailableModels.Empty();

    // Claude 3.7 Sonnet Thinking
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Claude37SonnetThinking,
        ELLMProvider::Anthropic,
        TEXT("claude-3-7-sonnet-latest"),
        TEXT("Claude 3.7 Sonnet Thinking"),
        TEXT("https://api.anthropic.com/v1/messages"),
        0.5f, // lower temperature for "thinking"
        0.9f,
        16384
    ));

    // Claude 3.7 Sonnet
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Claude37Sonnet,
        ELLMProvider::Anthropic,
        TEXT("claude-3-7-sonnet-latest"),
        TEXT("Claude 3.7 Sonnet"),
        TEXT("https://api.anthropic.com/v1/messages"),
        0.7f,
        0.95f,
        16384
    ));

    // Gemini 2.5 Pro
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Gemini25Pro,
        ELLMProvider::Google,
        TEXT("gemini-2.5-pro"),
        TEXT("Gemini 2.5 Pro"),
        TEXT("https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-pro:generateContent"),
        0.7f,
        0.95f,
        8192
    ));

    // GPT 4.1
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::GPT41,
        ELLMProvider::OpenAI,
        TEXT("gpt-4-1106-preview"),
        TEXT("GPT 4.1"),
        TEXT("https://api.openai.com/v1/chat/completions"),
        0.7f,
        0.95f,
        8192
    ));

    // Open AI O3 High
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::OpenAIO3High,
        ELLMProvider::OpenAI,
        TEXT("o3-high"),
        TEXT("Open AI O3 High"),
        TEXT("https://api.openai.com/v1/chat/completions"),
        0.7f,
        0.95f,
        8192
    ));
}

const TArray<FLLMModelConfig>& ULLMService::GetAvailableModels()
{
    if (AvailableModels.IsEmpty())
    {
        Initialize();
    }
    return AvailableModels;
}

const FLLMModelConfig* ULLMService::GetModelConfig(ELLMModel Model)
{
    if (AvailableModels.IsEmpty())
    {
        Initialize();
    }

    for (const FLLMModelConfig& Config : AvailableModels)
    {
        if (Config.Model == Model)
        {
            return &Config;
        }
    }

    return nullptr;
}

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ULLMService::CreateApiRequest(
    const FLLMModelConfig& ModelConfig,
    const FString& Prompt,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
    const FSceneGenieContext& Context)
{
    switch (ModelConfig.Provider)
    {
        case ELLMProvider::Anthropic:
            return CreateAnthropicApiRequest(ModelConfig, Prompt, Assets, Context);
        case ELLMProvider::OpenAI:
            return CreateOpenAIApiRequest(ModelConfig, Prompt, Assets, Context);
        case ELLMProvider::Google:
            return CreateGoogleApiRequest(ModelConfig, Prompt, Assets, Context);
        default:
            // Default to a simple HTTP request
            TSharedRef<IHttpRequest, ESPMode::ThreadSafe> DefaultRequest = FHttpModule::Get().CreateRequest();
            DefaultRequest->SetVerb("POST");
            DefaultRequest->SetHeader("Content-Type", "application/json");
            return DefaultRequest;
    }
}

TArray<FSceneGenieAction> ULLMService::ParseApiResponse(
    const FLLMModelConfig& ModelConfig,
    const FString& Response)
{
    switch (ModelConfig.Provider)
    {
        case ELLMProvider::Anthropic:
            return ParseAnthropicApiResponse(Response);
        case ELLMProvider::OpenAI:
            return ParseOpenAIApiResponse(Response);
        case ELLMProvider::Google:
            return ParseGoogleApiResponse(Response);
        default:
            // Default parsing (empty result)
            return TArray<FSceneGenieAction>();
    }
}

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ULLMService::CreateAnthropicApiRequest(
    const FLLMModelConfig& ModelConfig,
    const FString& Prompt,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
    const FSceneGenieContext& Context)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");
    HttpRequest->SetURL(ModelConfig.ApiEndpoint);
    HttpRequest->SetHeader("Content-Type", "application/json");
    HttpRequest->SetHeader("x-api-key", GetApiKey(ELLMProvider::Anthropic)); // Use secure API key retrieval
    HttpRequest->SetHeader("anthropic-version", "2023-06-01");

    // Generate system prompt with asset information
    FString SystemPrompt = GenerateSystemPrompt();

    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Create context JSON
    FString ContextJson = Context.ToJson();
    
    // Construct the JSON payload
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    JsonPayload->SetStringField("model", ModelConfig.ModelId);
    
    // Add system prompt as top-level parameter for Claude API
    JsonPayload->SetStringField("system", SystemPrompt);
    
    TArray<TSharedPtr<FJsonValue>> MessagesArray;
    
    // Add user message with prompt, context, and assets info
    TSharedPtr<FJsonObject> UserMessage = MakeShared<FJsonObject>();
    UserMessage->SetStringField("role", "user");
    
    FString UserContent = Prompt;
    UserContent += TEXT("\n\nContext information:\n");
    UserContent += ContextJson;
    UserContent += TEXT("\n\nAvailable assets:\n");
    UserContent += AssetsJson;
    UserContent += TEXT("\n\nRemember: Respond ONLY with a JSON array of actions. No explanations.");
    
    UserMessage->SetStringField("content", UserContent);
    MessagesArray.Add(MakeShared<FJsonValueObject>(UserMessage));
    
    // Add assistant prefill message to force JSON response (Claude technique)
    TSharedPtr<FJsonObject> AssistantMessage = MakeShared<FJsonObject>();
    AssistantMessage->SetStringField("role", "assistant");
    AssistantMessage->SetStringField("content", "[");
    MessagesArray.Add(MakeShared<FJsonValueObject>(AssistantMessage));
    
    JsonPayload->SetArrayField("messages", MessagesArray);
    JsonPayload->SetNumberField("max_tokens", ModelConfig.MaxTokens);
    JsonPayload->SetNumberField("temperature", ModelConfig.Temperature);
    JsonPayload->SetNumberField("top_p", ModelConfig.TopP);

    // Convert to JSON string
    FString JsonString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
    FJsonSerializer::Serialize(JsonPayload.ToSharedRef(), Writer);

    HttpRequest->SetContentAsString(JsonString);
    return HttpRequest;
}

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ULLMService::CreateOpenAIApiRequest(
    const FLLMModelConfig& ModelConfig,
    const FString& Prompt,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
    const FSceneGenieContext& Context)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");
    HttpRequest->SetURL(ModelConfig.ApiEndpoint);
    HttpRequest->SetHeader("Content-Type", "application/json");
    HttpRequest->SetHeader("Authorization", FString::Printf(TEXT("Bearer %s"), *GetApiKey(ELLMProvider::OpenAI)));

    // Generate system prompt
    FString SystemPrompt = GenerateSystemPrompt();
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Create context JSON
    FString ContextJson = Context.ToJson();
    
    // Construct the JSON payload
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    JsonPayload->SetStringField("model", ModelConfig.ModelId);
    
    TArray<TSharedPtr<FJsonValue>> MessagesArray;
    
    // Add system message
    TSharedPtr<FJsonObject> SystemMessage = MakeShared<FJsonObject>();
    SystemMessage->SetStringField("role", "system");
    SystemMessage->SetStringField("content", SystemPrompt);
    MessagesArray.Add(MakeShared<FJsonValueObject>(SystemMessage));
    
    // Add user message with prompt, context, and assets info
    TSharedPtr<FJsonObject> UserMessage = MakeShared<FJsonObject>();
    UserMessage->SetStringField("role", "user");
    
    FString UserContent = Prompt;
    UserContent += TEXT("\n\nContext information:\n");
    UserContent += ContextJson;
    UserContent += TEXT("\n\nAvailable assets:\n");
    UserContent += AssetsJson;
    UserContent += TEXT("\n\nRemember: Respond ONLY with a JSON array of actions. No explanations.");
    
    UserMessage->SetStringField("content", UserContent);
    MessagesArray.Add(MakeShared<FJsonValueObject>(UserMessage));
    
    JsonPayload->SetArrayField("messages", MessagesArray);
    JsonPayload->SetNumberField("max_tokens", ModelConfig.MaxTokens);
    JsonPayload->SetNumberField("temperature", ModelConfig.Temperature);
    JsonPayload->SetNumberField("top_p", ModelConfig.TopP);
    
    // Force JSON object response format for reliable parsing
    TSharedPtr<FJsonObject> ResponseFormat = MakeShared<FJsonObject>();
    ResponseFormat->SetStringField("type", "json_object");
    JsonPayload->SetObjectField("response_format", ResponseFormat);

    // Convert to JSON string
    FString JsonString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
    FJsonSerializer::Serialize(JsonPayload.ToSharedRef(), Writer);

    HttpRequest->SetContentAsString(JsonString);
    return HttpRequest;
}

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ULLMService::CreateGoogleApiRequest(
    const FLLMModelConfig& ModelConfig,
    const FString& Prompt,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
    const FSceneGenieContext& Context)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");

    // Append API key to URL
    FString FullUrl = FString::Printf(TEXT("%s?key=%s"), *ModelConfig.ApiEndpoint, *GetApiKey(ELLMProvider::Google));
    HttpRequest->SetURL(FullUrl);
    HttpRequest->SetHeader("Content-Type", "application/json");

    // Generate system prompt
    FString SystemPrompt = GenerateSystemPrompt();
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Create context JSON
    FString ContextJson = Context.ToJson();
    
    // Construct the JSON payload (Gemini format is different from OpenAI/Anthropic)
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    
    TArray<TSharedPtr<FJsonValue>> ContentsArray;
    
    // Add system message as part
    TSharedPtr<FJsonObject> SystemPart = MakeShared<FJsonObject>();
    SystemPart->SetStringField("role", "system");
    SystemPart->SetStringField("parts", SystemPrompt);
    ContentsArray.Add(MakeShared<FJsonValueObject>(SystemPart));
    
    // Add user message as part
    TSharedPtr<FJsonObject> UserPart = MakeShared<FJsonObject>();
    UserPart->SetStringField("role", "user");
    
    FString UserContent = Prompt;
    UserContent += TEXT("\n\nContext information:\n");
    UserContent += ContextJson;
    UserContent += TEXT("\n\nAvailable assets:\n");
    UserContent += AssetsJson;
    UserContent += TEXT("\n\nRemember: Respond ONLY with a JSON array of actions. No explanations.");
    
    UserPart->SetStringField("parts", UserContent);
    ContentsArray.Add(MakeShared<FJsonValueObject>(UserPart));
    
    JsonPayload->SetArrayField("contents", ContentsArray);
    
    // Generation config
    TSharedPtr<FJsonObject> GenerationConfig = MakeShared<FJsonObject>();
    GenerationConfig->SetNumberField("temperature", ModelConfig.Temperature);
    GenerationConfig->SetNumberField("topP", ModelConfig.TopP);
    GenerationConfig->SetNumberField("maxOutputTokens", ModelConfig.MaxTokens);
    
    // Force structured JSON output for reliable parsing
    GenerationConfig->SetStringField("responseMimeType", "application/json");
    
    JsonPayload->SetObjectField("generationConfig", GenerationConfig);

    // Convert to JSON string
    FString JsonString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
    FJsonSerializer::Serialize(JsonPayload.ToSharedRef(), Writer);

    HttpRequest->SetContentAsString(JsonString);
    return HttpRequest;
}

TArray<FSceneGenieAction> ULLMService::ParseAnthropicApiResponse(const FString& Response)
{
    TArray<FSceneGenieAction> Actions;
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Response);

    if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
    {
        // Extract content from Claude's response
        // Claude's response format: { "content": [{ "type": "text", "text": "..." }] }
        const TArray<TSharedPtr<FJsonValue>>* ContentArray;
        if (JsonObject->TryGetArrayField(TEXT("content"), ContentArray) && ContentArray->Num() > 0)
        {
            FString Content;
            const TSharedPtr<FJsonObject>* ContentObj = nullptr;
            if ((*ContentArray)[0]->TryGetObject(ContentObj) && ContentObj != nullptr)
            {
                if ((*ContentObj)->TryGetStringField(TEXT("text"), Content))
                {
                    // With prefill, Claude continues from "[" so we need to prepend it
                    if (!Content.StartsWith("["))
                    {
                        Content = TEXT("[") + Content;
                    }
                    
                    // Ensure the JSON array is properly closed
                    if (!Content.EndsWith("]"))
                    {
                        // Find the last complete object and add closing bracket
                        int32 LastBracePos = Content.FindLastCharByPredicate([](TCHAR C) { return C == '}'; });
                        if (LastBracePos != INDEX_NONE)
                        {
                            Content = Content.Left(LastBracePos + 1) + TEXT("]");
                        }
                        else
                        {
                            Content += TEXT("]");
                        }
                    }
                    
                    // Try direct parsing first (for prefilled responses)
                    FString ActionsJson = Content;
                    
                    // Parse the JSON array
                    TArray<TSharedPtr<FJsonValue>> ActionsArray;
                    TSharedRef<TJsonReader<>> ActionsReader = TJsonReaderFactory<>::Create(ActionsJson);
                    if (FJsonSerializer::Deserialize(ActionsReader, ActionsArray))
                    {
                        for (const TSharedPtr<FJsonValue>& ActionValue : ActionsArray)
                        {
                            if (ActionValue->Type == EJson::Object)
                            {
                                TSharedPtr<FJsonObject> ActionObject = ActionValue->AsObject();
                                
                                FString ActionName;
                                if (ActionObject->TryGetStringField(TEXT("ActionName"), ActionName) || 
                                    ActionObject->TryGetStringField(TEXT("actionName"), ActionName) ||
                                    ActionObject->TryGetStringField(TEXT("action"), ActionName))
                                {
                                    FSceneGenieAction Action(ActionName);
                                    
                                    // Extract parameters
                                    const TSharedPtr<FJsonObject>* ParamsObject;
                                    if (ActionObject->TryGetObjectField(TEXT("Parameters"), ParamsObject) || 
                                        ActionObject->TryGetObjectField(TEXT("parameters"), ParamsObject))
                                    {
                                        for (const auto& Pair : (*ParamsObject)->Values)
                                        {
                                            if (Pair.Value->Type == EJson::String)
                                            {
                                                Action.Parameters.Add(Pair.Key, Pair.Value->AsString());
                                            }
                                            else
                                            {
                                                // Convert non-string values to string
                                                FString ParamValueStr;
                                                if (Pair.Value->Type == EJson::Number)
                                                {
                                                    ParamValueStr = FString::SanitizeFloat(Pair.Value->AsNumber());
                                                }
                                                else if (Pair.Value->Type == EJson::Boolean)
                                                {
                                                    ParamValueStr = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
                                                }
                                                else if (Pair.Value->Type == EJson::Array)
                                                {
                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                    FJsonSerializer::Serialize(Pair.Value->AsArray(), Writer);
                                                }
                                                else if (Pair.Value->Type == EJson::Object)
                                                {
                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                    FJsonSerializer::Serialize(Pair.Value->AsObject().ToSharedRef(), Writer);
                                                }
                                                else
                                                {
                                                    ParamValueStr = TEXT("null");
                                                }
                                                Action.Parameters.Add(Pair.Key, ParamValueStr);
                                            }
                                        }
                                    }
                                    
                                    Actions.Add(Action);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    return Actions;
}

TArray<FSceneGenieAction> ULLMService::ParseOpenAIApiResponse(const FString& Response)
{
    TArray<FSceneGenieAction> Actions;
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Response);

    if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
    {
        // Extract content from OpenAI's response
        const TArray<TSharedPtr<FJsonValue>>* ChoicesArray;
        if (JsonObject->TryGetArrayField(TEXT("choices"), ChoicesArray) && ChoicesArray->Num() > 0)
        {
            const TSharedPtr<FJsonObject>* MessageObject;
            if ((*ChoicesArray)[0]->AsObject()->TryGetObjectField(TEXT("message"), MessageObject))
            {
                FString Content;
                if ((*MessageObject)->TryGetStringField(TEXT("content"), Content))
                {
                    // With response_format="json_object", the content should be pure JSON
                    // First try direct parsing as JSON array
                    TArray<TSharedPtr<FJsonValue>> ActionsArray;
                    TSharedRef<TJsonReader<>> ActionsReader = TJsonReaderFactory<>::Create(Content);
                    
                    if (FJsonSerializer::Deserialize(ActionsReader, ActionsArray))
                    {
                        // Direct JSON array parsing succeeded
                        for (const TSharedPtr<FJsonValue>& ActionValue : ActionsArray)
                        {
                            if (ActionValue->Type == EJson::Object)
                            {
                                TSharedPtr<FJsonObject> ActionObject = ActionValue->AsObject();
                                
                                FString ActionName;
                                if (ActionObject->TryGetStringField(TEXT("ActionName"), ActionName) || 
                                    ActionObject->TryGetStringField(TEXT("actionName"), ActionName) ||
                                    ActionObject->TryGetStringField(TEXT("action"), ActionName))
                                {
                                    FSceneGenieAction Action(ActionName);
                                    
                                    // Extract parameters
                                    const TSharedPtr<FJsonObject>* ParamsObject;
                                    if (ActionObject->TryGetObjectField(TEXT("Parameters"), ParamsObject) || 
                                        ActionObject->TryGetObjectField(TEXT("parameters"), ParamsObject))
                                    {
                                        for (const auto& Pair : (*ParamsObject)->Values)
                                        {
                                            if (Pair.Value->Type == EJson::String)
                                            {
                                                Action.Parameters.Add(Pair.Key, Pair.Value->AsString());
                                            }
                                            else
                                            {
                                                // Convert non-string values to string
                                                FString ParamValueStr;
                                                if (Pair.Value->Type == EJson::Number)
                                                {
                                                    ParamValueStr = FString::SanitizeFloat(Pair.Value->AsNumber());
                                                }
                                                else if (Pair.Value->Type == EJson::Boolean)
                                                {
                                                    ParamValueStr = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
                                                }
                                                else if (Pair.Value->Type == EJson::Array)
                                                {
                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                    FJsonSerializer::Serialize(Pair.Value->AsArray(), Writer);
                                                }
                                                else if (Pair.Value->Type == EJson::Object)
                                                {
                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                    FJsonSerializer::Serialize(Pair.Value->AsObject().ToSharedRef(), Writer);
                                                }
                                                else
                                                {
                                                    ParamValueStr = TEXT("null");
                                                }
                                                Action.Parameters.Add(Pair.Key, ParamValueStr);
                                            }
                                        }
                                    }
                                    
                                    Actions.Add(Action);
                                }
                            }
                        }
                    }
                    else
                    {
                        // Fallback to old parsing method for compatibility
                        int32 StartPos = Content.Find("[");
                        int32 EndPos = Content.FindLastCharByPredicate([](TCHAR C) { return C == ']'; });

                        if (StartPos != INDEX_NONE && EndPos != INDEX_NONE && EndPos > StartPos)
                        {
                            FString ActionsJson = Content.Mid(StartPos, EndPos - StartPos + 1);
                            
                            // Parse the JSON array
                            TSharedRef<TJsonReader<>> FallbackReader = TJsonReaderFactory<>::Create(ActionsJson);
                            if (FJsonSerializer::Deserialize(FallbackReader, ActionsArray))
                            {
                                for (const TSharedPtr<FJsonValue>& ActionValue : ActionsArray)
                                {
                                    if (ActionValue->Type == EJson::Object)
                                    {
                                        TSharedPtr<FJsonObject> ActionObject = ActionValue->AsObject();
                                        
                                        FString ActionName;
                                        if (ActionObject->TryGetStringField(TEXT("ActionName"), ActionName) || 
                                            ActionObject->TryGetStringField(TEXT("actionName"), ActionName) ||
                                            ActionObject->TryGetStringField(TEXT("action"), ActionName))
                                        {
                                            FSceneGenieAction Action(ActionName);
                                            
                                            // Extract parameters
                                            const TSharedPtr<FJsonObject>* ParamsObject;
                                            if (ActionObject->TryGetObjectField(TEXT("Parameters"), ParamsObject) || 
                                                ActionObject->TryGetObjectField(TEXT("parameters"), ParamsObject))
                                            {
                                                for (const auto& Pair : (*ParamsObject)->Values)
                                                {
                                                    if (Pair.Value->Type == EJson::String)
                                                    {
                                                        Action.Parameters.Add(Pair.Key, Pair.Value->AsString());
                                                    }
                                                    else
                                                    {
                                                        // Convert non-string values to string
                                                        FString ParamValueStr;
                                                        if (Pair.Value->Type == EJson::Number)
                                                        {
                                                            ParamValueStr = FString::SanitizeFloat(Pair.Value->AsNumber());
                                                        }
                                                        else if (Pair.Value->Type == EJson::Boolean)
                                                        {
                                                            ParamValueStr = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
                                                        }
                                                        else if (Pair.Value->Type == EJson::Array)
                                                        {
                                                            TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                            FJsonSerializer::Serialize(Pair.Value->AsArray(), Writer);
                                                        }
                                                        else if (Pair.Value->Type == EJson::Object)
                                                        {
                                                            TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                            FJsonSerializer::Serialize(Pair.Value->AsObject().ToSharedRef(), Writer);
                                                        }
                                                        else
                                                        {
                                                            ParamValueStr = TEXT("null");
                                                        }
                                                        Action.Parameters.Add(Pair.Key, ParamValueStr);
                                                    }
                                                }
                                            }
                                            
                                            Actions.Add(Action);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    return Actions;
}

TArray<FSceneGenieAction> ULLMService::ParseGoogleApiResponse(const FString& Response)
{
    TArray<FSceneGenieAction> Actions;
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Response);

    if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
    {
        // Extract content from Google's response: { "candidates": [ { "content": { "parts": [ { "text": "..." } ] } } ] }
        const TArray<TSharedPtr<FJsonValue>>* CandidatesArray;
        if (JsonObject->TryGetArrayField(TEXT("candidates"), CandidatesArray) && CandidatesArray->Num() > 0)
        {
            const TSharedPtr<FJsonObject>* CandidateObject;
            if ((*CandidatesArray)[0]->TryGetObject(CandidateObject))
            {
                const TSharedPtr<FJsonObject>* ContentObject;
                if ((*CandidateObject)->TryGetObjectField(TEXT("content"), ContentObject))
                {
                    const TArray<TSharedPtr<FJsonValue>>* PartsArray;
                    if ((*ContentObject)->TryGetArrayField(TEXT("parts"), PartsArray) && PartsArray->Num() > 0)
                    {
                        const TSharedPtr<FJsonObject>* PartObject;
                        if ((*PartsArray)[0]->TryGetObject(PartObject))
                        {
                            FString Text;
                            if ((*PartObject)->TryGetStringField(TEXT("text"), Text))
                            {
                                // Find JSON array in the content
                                int32 StartPos = Text.Find(TEXT("["));
                                int32 EndPos = Text.FindLastCharByPredicate([](TCHAR C) { return C == ']'; });

                                if (StartPos != INDEX_NONE && EndPos != INDEX_NONE && EndPos > StartPos)
                                {
                                    FString ActionsJson = Text.Mid(StartPos, EndPos - StartPos + 1);
                                    
                                    // Parse the JSON array
                                    TArray<TSharedPtr<FJsonValue>> ActionsArray;
                                    TSharedRef<TJsonReader<>> ActionsReader = TJsonReaderFactory<>::Create(ActionsJson);
                                    if (FJsonSerializer::Deserialize(ActionsReader, ActionsArray))
                                    {
                                        for (const TSharedPtr<FJsonValue>& ActionValue : ActionsArray)
                                        {
                                            if (ActionValue->Type == EJson::Object)
                                            {
                                                TSharedPtr<FJsonObject> ActionObject = ActionValue->AsObject();
                                                
                                                FString ActionName;
                                                if (ActionObject->TryGetStringField(TEXT("ActionName"), ActionName) || 
                                                    ActionObject->TryGetStringField(TEXT("actionName"), ActionName) ||
                                                    ActionObject->TryGetStringField(TEXT("action"), ActionName))
                                                {
                                                    FSceneGenieAction Action(ActionName);
                                                    
                                                    // Extract parameters
                                                    const TSharedPtr<FJsonObject>* ParamsObject;
                                                    if (ActionObject->TryGetObjectField(TEXT("Parameters"), ParamsObject) || 
                                                        ActionObject->TryGetObjectField(TEXT("parameters"), ParamsObject))
                                                    {
                                                        for (const auto& Pair : (*ParamsObject)->Values)
                                                        {
                                                            if (Pair.Value->Type == EJson::String)
                                                            {
                                                                Action.Parameters.Add(Pair.Key, Pair.Value->AsString());
                                                            }
                                                            else
                                                            {
                                                                // Convert non-string values to string
                                                                FString ParamValueStr;
                                                                if (Pair.Value->Type == EJson::Number)
                                                                {
                                                                    ParamValueStr = FString::SanitizeFloat(Pair.Value->AsNumber());
                                                                }
                                                                else if (Pair.Value->Type == EJson::Boolean)
                                                                {
                                                                    ParamValueStr = Pair.Value->AsBool() ? TEXT("true") : TEXT("false");
                                                                }
                                                                else if (Pair.Value->Type == EJson::Array)
                                                                {
                                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                                    FJsonSerializer::Serialize(Pair.Value->AsArray(), Writer);
                                                                }
                                                                else if (Pair.Value->Type == EJson::Object)
                                                                {
                                                                    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ParamValueStr);
                                                                    FJsonSerializer::Serialize(Pair.Value->AsObject().ToSharedRef(), Writer);
                                                                }
                                                                else
                                                                {
                                                                    ParamValueStr = TEXT("null");
                                                                }
                                                                Action.Parameters.Add(Pair.Key, ParamValueStr);
                                                            }
                                                        }
                                                    }
                                                    
                                                    Actions.Add(Action);
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    return Actions;
}

TSharedPtr<FJsonObject> FLLMModelConfig::ToProviderSpecificJson(const FString& Prompt, const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets) const
{
    TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
    
    // Basic configuration common to all providers
    JsonObject->SetStringField("model", ModelId);
    JsonObject->SetNumberField("temperature", Temperature);
    JsonObject->SetNumberField("maxTokens", MaxTokens);
    JsonObject->SetNumberField("topP", TopP);
    
    // Provider-specific configuration
    switch (Provider)
    {
        case ELLMProvider::Anthropic:
            // Claude-specific fields
            JsonObject->SetStringField("anthropic_version", "2023-06-01");
            break;
            
        case ELLMProvider::OpenAI:
            // OpenAI-specific fields
            JsonObject->SetBoolField("stream", false);
            break;
            
        case ELLMProvider::Google:
            // Google-specific fields
            {
                TSharedPtr<FJsonObject> SafetySettings = MakeShared<FJsonObject>();
                SafetySettings->SetNumberField("harmBlockThreshold", 2);
                JsonObject->SetObjectField("safetySettings", SafetySettings);
            }
            break;
            
        default:
            break;
    }
    
    return JsonObject;
}

FString ULLMService::GetApiKey(ELLMProvider Provider)
{
    if (ApiKeys.Contains(Provider))
    {
        return ApiKeys[Provider];
    }
    
    // Return empty string if no API key is set
    return TEXT("");
}

void ULLMService::SetApiKey(ELLMProvider Provider, const FString& ApiKey)
{
    ApiKeys.Add(Provider, ApiKey);
} 