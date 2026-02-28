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
    
    // Add viewport actors (minimal info only)
    TArray<TSharedPtr<FJsonValue>> ViewportActorsArray;
    for (const FSceneGenieMinimalActorInfo& Actor : ViewportActors)
    {
        TSharedPtr<FJsonObject> ActorObj = MakeShared<FJsonObject>();
        ActorObj->SetStringField("class", Actor.ActorClass);
        ActorObj->SetStringField("name", Actor.ActorName);
        
        TSharedPtr<FJsonObject> LocationObj = MakeShared<FJsonObject>();
        LocationObj->SetNumberField("x", FMath::RoundToFloat(Actor.Location.X));
        LocationObj->SetNumberField("y", FMath::RoundToFloat(Actor.Location.Y));
        LocationObj->SetNumberField("z", FMath::RoundToFloat(Actor.Location.Z));
        ActorObj->SetObjectField("location", LocationObj);
        
        TSharedPtr<FJsonObject> SizeObj = MakeShared<FJsonObject>();
        SizeObj->SetNumberField("x", FMath::RoundToFloat(Actor.BoxSize.X));
        SizeObj->SetNumberField("y", FMath::RoundToFloat(Actor.BoxSize.Y));
        SizeObj->SetNumberField("z", FMath::RoundToFloat(Actor.BoxSize.Z));
        ActorObj->SetObjectField("size", SizeObj);
        
        ViewportActorsArray.Add(MakeShared<FJsonValueObject>(ActorObj));
    }
    JsonObject->SetArrayField("viewportActors", ViewportActorsArray);
    
    // Add center of mass
    TSharedPtr<FJsonObject> CenterObj = MakeShared<FJsonObject>();
    CenterObj->SetNumberField("x", FMath::RoundToFloat(SceneCenterOfMass.X));
    CenterObj->SetNumberField("y", FMath::RoundToFloat(SceneCenterOfMass.Y));
    CenterObj->SetNumberField("z", FMath::RoundToFloat(SceneCenterOfMass.Z));
    JsonObject->SetObjectField("sceneCenterOfMass", CenterObj);
    
    JsonObject->SetNumberField("visibleActorCount", VisibleActorCount);
    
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
    
    // Add selected actors array
    if (SelectedActors.Num() > 0)
    {
        TArray<TSharedPtr<FJsonValue>> SelectedActorsArray;
        for (const FSceneGenieSelectedActorInfo& ActorInfo : SelectedActors)
        {
            SelectedActorsArray.Add(MakeShared<FJsonValueObject>(ActorInfo.ToJson()));
        }
        JsonObject->SetArrayField("selectedActors", SelectedActorsArray);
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

FString ULLMService::GenerateSystemPrompt(const FSceneGenieContext& Context)
{
    FString ContextInfo;
    
    // Add viewport camera information
    ContextInfo += FString::Printf(
        TEXT("CURRENT SCENE CONTEXT:\n")
        TEXT("Viewport Camera:\n")
        TEXT("- Position: X=%.2f, Y=%.2f, Z=%.2f\n")
        TEXT("- Direction: X=%.2f, Y=%.2f, Z=%.2f\n")
        TEXT("- Up Vector: X=%.2f, Y=%.2f, Z=%.2f\n")
        TEXT("- Field of View: %.1f degrees\n")
        TEXT("- Aspect Ratio: %.3f\n")
        TEXT("- Grid Snap Size: %.1f units\n\n"),
        Context.CameraPosition.X, Context.CameraPosition.Y, Context.CameraPosition.Z,
        Context.CameraDirection.X, Context.CameraDirection.Y, Context.CameraDirection.Z,
        Context.CameraUp.X, Context.CameraUp.Y, Context.CameraUp.Z,
        Context.ViewportFOV,
        Context.ViewportAspectRatio,
        Context.GridSnapSize
    );
    
    // Add selected actors information if available
    if (Context.SelectedActors.Num() > 0)
    {
        ContextInfo += FString::Printf(TEXT("Selected Actors (%d):\n"), Context.SelectedActors.Num());
        for (int32 i = 0; i < Context.SelectedActors.Num(); i++)
        {
            const FSceneGenieSelectedActorInfo& ActorInfo = Context.SelectedActors[i];
            ContextInfo += FString::Printf(
                TEXT("- Actor %d: %s\n")
                TEXT("  - Type: %s\n")
                TEXT("  - Position: X=%.2f, Y=%.2f, Z=%.2f\n")
                TEXT("  - Bounds Min: X=%.2f, Y=%.2f, Z=%.2f\n")
                TEXT("  - Bounds Max: X=%.2f, Y=%.2f, Z=%.2f\n")
                TEXT("  - Size: X=%.2f, Y=%.2f, Z=%.2f\n"),
                i + 1,
                *ActorInfo.Name,
                *ActorInfo.Type,
                ActorInfo.Position.X, ActorInfo.Position.Y, ActorInfo.Position.Z,
                ActorInfo.BoundsMin.X, ActorInfo.BoundsMin.Y, ActorInfo.BoundsMin.Z,
                ActorInfo.BoundsMax.X, ActorInfo.BoundsMax.Y, ActorInfo.BoundsMax.Z,
                ActorInfo.BoundsMax.X - ActorInfo.BoundsMin.X,
                ActorInfo.BoundsMax.Y - ActorInfo.BoundsMin.Y,
                ActorInfo.BoundsMax.Z - ActorInfo.BoundsMin.Z
            );
        }
        ContextInfo += TEXT("\n");
    }
    
    // Add landscape information
    ContextInfo += FString::Printf(
        TEXT("Landscape: %s\n"),
        Context.bHasLandscape ? TEXT("Present") : TEXT("Not present")
    );
    
    if (Context.bHasLandscape && Context.LandscapeHeightSamples.Num() > 0)
    {
        ContextInfo += TEXT("- Sample Heights:\n");
        for (int32 i = 0; i < FMath::Min(3, Context.LandscapeHeightSamples.Num()); i++)
        {
            const FVector& Sample = Context.LandscapeHeightSamples[i];
            ContextInfo += FString::Printf(
                TEXT("  - Point %d: X=%.0f, Y=%.0f, Height=%.0f\n"),
                i + 1, Sample.X, Sample.Y, Sample.Z
            );
        }
    }
    ContextInfo += TEXT("\n");
    
    // Add world bounds
    ContextInfo += FString::Printf(
        TEXT("World Bounds:\n")
        TEXT("- Min: X=%.2f, Y=%.2f, Z=%.2f\n")
        TEXT("- Max: X=%.2f, Y=%.2f, Z=%.2f\n")
        TEXT("- Size: X=%.2f, Y=%.2f, Z=%.2f\n\n"),
        Context.WorldBoundsMin.X, Context.WorldBoundsMin.Y, Context.WorldBoundsMin.Z,
        Context.WorldBoundsMax.X, Context.WorldBoundsMax.Y, Context.WorldBoundsMax.Z,
        Context.WorldBoundsMax.X - Context.WorldBoundsMin.X,
        Context.WorldBoundsMax.Y - Context.WorldBoundsMin.Y,
        Context.WorldBoundsMax.Z - Context.WorldBoundsMin.Z
    );
    
    // Add viewport-visible actors information
    ContextInfo += FString::Printf(
        TEXT("Viewport-Visible Actors (%d):\n"),
        Context.Composition.VisibleActorCount
    );
    
    // Show first 10 actors for context, grouped by type
    TMap<FString, int32> ActorTypeCounts;
    for (const auto& Actor : Context.Composition.ViewportActors)
    {
        ActorTypeCounts.FindOrAdd(Actor.ActorClass)++;
    }
    
    for (const auto& Pair : ActorTypeCounts)
    {
        ContextInfo += FString::Printf(TEXT("- %s: %d visible\n"), *Pair.Key, Pair.Value);
    }
    ContextInfo += TEXT("\n");
    
    // Basic environment context (simplified)
    ContextInfo += FString::Printf(
        TEXT("Environment: %s (%s)\n\n"),
        *Context.Environment.EnvironmentType,
        *Context.Environment.ArchitecturalStyle
    );
    

    
    return FString::Printf(
        TEXT("You place assets in Unreal Engine 5 scenes using the provided viewport screenshot and asset data.\n\n")
        TEXT("CRITICAL: Respond ONLY with valid JSON array. No explanations, comments, or text.\n\n")
        TEXT("VIEWPORT SCREENSHOT: Shows the current scene from camera perspective. Use this to understand scene layout, ")
        TEXT("existing objects, terrain, and placement context. Place new assets to fit naturally.\n\n")
        TEXT("%s")  // Dynamic context info
        TEXT("ASSETS: JSON with name, path, assetType, boxExtent. Asset thumbnails show orbital camera view ")
        TEXT("(StaticMesh: pitch -11.25°, yaw -157.5°) for orientation reference.\n\n")
        TEXT("TOOLS:\n")
        TEXT("place_asset: asset_path(string), location{x,y,z}, rotation{pitch,yaw,roll}, scale{x,y,z}\n")
        TEXT("rotate_asset: asset_id(string), rotation{pitch,yaw,roll}, relative(bool)\n")
        TEXT("set_scale: asset_id(string), scale{x,y,z}\n")
        TEXT("group_assets: asset_ids[string], group_name(string)\n")
        TEXT("add_lighting: light_type(string), location{x,y,z}, intensity(float), color{r,g,b}\n")
        TEXT("apply_material: asset_id(string), material_path(string), slot_index(int)\n")
        TEXT("align_to_surface: asset_id(string), trace_direction{x,y,z}, offset(float)\n")
        TEXT("distribute_in_bounds: asset_paths[string], bounds_min{x,y,z}, bounds_max{x,y,z}, count(int), pattern(string)\n")
        TEXT("delete_asset: asset_id(string)\n\n")
        TEXT("PLACEMENT: \n")
        TEXT("- Use selectedActors array for references to existing objects\n")
        TEXT("- Place on ground/landscape (use heightAtPoints Z values)\n")
        TEXT("- ALWAYS provide rotation values - don't leave default! Vary rotations for multiple same objects. Typically, rotation is {pitch: 0, yaw: 0, roll: 0} by default but adjust yaw randomly or as needed to avoid repetitive placement.\n")
        TEXT("- Scale usually default (1,1,1) unless specified\n")
        TEXT("- Unreal units: 100 = 1 meter\n")
        TEXT("- Use thumbnail orientation for proper front-facing placement\n")
        TEXT("- Respect usageContext (Indoor/Outdoor/Both)\n\n")
        TEXT("OUTPUT: JSON array only. Each action: {\"action\":\"name\", \"parameters\":{...}}\n")
        TEXT("Round floats to 2 decimals. Use explicit parameters instead of nested ones for safety.\n")
        TEXT("Example:\n")
        TEXT("[{\"action\":\"place_asset\",\"parameters\":{\"asset_path\":\"/Game/Props/SM_Chair\",\"location\":{\"x\":0,\"y\":0,\"z\":0},\"rotation\":{\"pitch\":0,\"yaw\":15,\"roll\":0}}}]"),
        *ContextInfo
    );
}

void ULLMService::Initialize()
{
    // Add available models
    AvailableModels.Empty();

    // Claude Sonnet 4.0 Thinking
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Claude4SonnetThinking,
        ELLMProvider::Anthropic,
        TEXT("claude-sonnet-4-20250514"),
        TEXT("Claude Sonnet 4.0 Thinking"),
        TEXT("https://api.anthropic.com/v1/messages"),
        1, // temperature must be 1 for thinking models
        0.95f,
        20000, // max tokens
        10000  // thinking budget
    ));

    // Claude Sonnet 4.0
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Claude4Sonnet,
        ELLMProvider::Anthropic,
        TEXT("claude-sonnet-4-20250514"),
        TEXT("Claude Sonnet 4.0"),
        TEXT("https://api.anthropic.com/v1/messages"),
        0.6f, // higher temperature for creativity
        0.9f,
        16384, // max tokens
        10000  // thinking budget (not used for non-thinking models, but kept for consistency)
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
        TEXT("o3-mini"), // Actually o3-mini since there is no o3-high for open api chat completions
        TEXT("Open AI O3 Mini"),
        TEXT("https://api.openai.com/v1/chat/completions"),
        1.0f,
        1.0f,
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

    // Generate system prompt with context information
    FString SystemPrompt = GenerateSystemPrompt(Context);
    
    // Log the system prompt
    UE_LOG(LogTemp, Log, TEXT("=== SYSTEM PROMPT FOR ANTHROPIC ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *SystemPrompt);
    UE_LOG(LogTemp, Log, TEXT("=== END SYSTEM PROMPT ==="));

    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Log the detailed asset JSON being sent to LLM
    UE_LOG(LogTemp, Log, TEXT("=== DETAILED ASSET DATA BEING SENT TO LLM ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *AssetsJson);
    UE_LOG(LogTemp, Log, TEXT("=== END DETAILED ASSET DATA ==="));
    
    // Context information is now included in the system prompt, no need for separate JSON
    
    // Construct the JSON payload
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    JsonPayload->SetStringField("model", ModelConfig.ModelId);
    
    // Add system prompt as top-level parameter for Claude API
    JsonPayload->SetStringField("system", SystemPrompt);
    
    TArray<TSharedPtr<FJsonValue>> MessagesArray;
    
    // Add user message with prompt, context, and assets info
    TSharedPtr<FJsonObject> UserMessage = MakeShared<FJsonObject>();
    UserMessage->SetStringField("role", "user");
    
    // Create content array for multimodal support
    TArray<TSharedPtr<FJsonValue>> ContentArray;
    
    // Add text content
    TSharedPtr<FJsonObject> TextContent = MakeShared<FJsonObject>();
    TextContent->SetStringField("type", "text");
    
    FString UserTextContent = Prompt;
    UserTextContent += TEXT("\n\nAvailable assets:\n");
    UserTextContent += AssetsJson;
    UserTextContent += TEXT("\n\nRemember: Respond ONLY with a JSON array of actions. No explanations.");
    
    TextContent->SetStringField("text", UserTextContent);
    ContentArray.Add(MakeShared<FJsonValueObject>(TextContent));
    
    // Add viewport screenshot if available
    if (!Context.ViewportScreenshotBase64.IsEmpty())
    {
        TSharedPtr<FJsonObject> ImageContent = MakeShared<FJsonObject>();
        ImageContent->SetStringField("type", "image");
        
        TSharedPtr<FJsonObject> ImageSource = MakeShared<FJsonObject>();
        ImageSource->SetStringField("type", "base64");
        ImageSource->SetStringField("media_type", "image/png");
        ImageSource->SetStringField("data", Context.ViewportScreenshotBase64);
        
        ImageContent->SetObjectField("source", ImageSource);
        ContentArray.Add(MakeShared<FJsonValueObject>(ImageContent));
        
        UE_LOG(LogTemp, Log, TEXT("Added viewport screenshot to LLM request (size: %d characters)"), Context.ViewportScreenshotBase64.Len());
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("No viewport screenshot available for LLM request"));
    }
    
    UserMessage->SetArrayField("content", ContentArray);
    MessagesArray.Add(MakeShared<FJsonValueObject>(UserMessage));
    
    // Add assistant prefill message to force JSON response (Claude technique)
    // Skip prefill for thinking models as they require special content structure
    if (ModelConfig.Model != ELLMModel::Claude4SonnetThinking)
    {
        TSharedPtr<FJsonObject> AssistantMessage = MakeShared<FJsonObject>();
        AssistantMessage->SetStringField("role", "assistant");
        AssistantMessage->SetStringField("content", "[");
        MessagesArray.Add(MakeShared<FJsonValueObject>(AssistantMessage));
    }
    
    JsonPayload->SetArrayField("messages", MessagesArray);
    JsonPayload->SetNumberField("max_tokens", ModelConfig.MaxTokens);
    
    // Add thinking configuration for thinking models (correct API structure)
    if (ModelConfig.Model == ELLMModel::Claude4SonnetThinking)
    {
        // For thinking models, temperature MUST be exactly 1.0
        JsonPayload->SetNumberField("temperature", 1.0);
        // For thinking models, top_p must be > 0.95 or unset - we'll set it to 0.96
        JsonPayload->SetNumberField("top_p", 0.96);
        
        TSharedPtr<FJsonObject> ThinkingConfig = MakeShared<FJsonObject>();
        ThinkingConfig->SetStringField("type", "enabled");
        ThinkingConfig->SetNumberField("budget_tokens", FMath::Max(1024, ModelConfig.ThinkingBudget));
        JsonPayload->SetObjectField("thinking", ThinkingConfig);
    }
    else
    {
        // For non-thinking models, use configured temperature
        JsonPayload->SetNumberField("temperature", ModelConfig.Temperature);
        JsonPayload->SetNumberField("top_p", ModelConfig.TopP);
    }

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
    FString SystemPrompt = GenerateSystemPrompt(Context);
    
    // Log the system prompt
    UE_LOG(LogTemp, Log, TEXT("=== SYSTEM PROMPT FOR OPENAI ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *SystemPrompt);
    UE_LOG(LogTemp, Log, TEXT("=== END SYSTEM PROMPT ==="));
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Log the detailed asset JSON being sent to LLM
    UE_LOG(LogTemp, Log, TEXT("=== DETAILED ASSET DATA BEING SENT TO LLM ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *AssetsJson);
    UE_LOG(LogTemp, Log, TEXT("=== END DETAILED ASSET DATA ==="));
    
    // Context information is now included in the system prompt, no need for separate JSON
    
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
    FString SystemPrompt = GenerateSystemPrompt(Context);
    
    // Log the system prompt
    UE_LOG(LogTemp, Log, TEXT("=== SYSTEM PROMPT FOR GOOGLE ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *SystemPrompt);
    UE_LOG(LogTemp, Log, TEXT("=== END SYSTEM PROMPT ==="));
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Log the detailed asset JSON being sent to LLM
    UE_LOG(LogTemp, Log, TEXT("=== DETAILED ASSET DATA BEING SENT TO LLM ==="));
    UE_LOG(LogTemp, Log, TEXT("%s"), *AssetsJson);
    UE_LOG(LogTemp, Log, TEXT("=== END DETAILED ASSET DATA ==="));
    
    // Context information is now included in the system prompt, no need for separate JSON
    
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
        // For thinking models: { "content": [{ "type": "thinking", "text": "..." }, { "type": "text", "text": "..." }] }
        const TArray<TSharedPtr<FJsonValue>>* ContentArray;
        if (JsonObject->TryGetArrayField(TEXT("content"), ContentArray) && ContentArray->Num() > 0)
        {
            FString Content;
            
            // For thinking models, find the last text block (skip thinking blocks)
            for (int32 i = ContentArray->Num() - 1; i >= 0; i--)
            {
                const TSharedPtr<FJsonObject>* ContentObj = nullptr;
                if ((*ContentArray)[i]->TryGetObject(ContentObj) && ContentObj != nullptr)
                {
                    FString BlockType;
                    if ((*ContentObj)->TryGetStringField(TEXT("type"), BlockType) && BlockType == TEXT("text"))
                    {
                        if ((*ContentObj)->TryGetStringField(TEXT("text"), Content))
                        {
                            break; // Found the text content block
                        }
                    }
                }
            }
            
            if (!Content.IsEmpty())
            {
                // For models without prefill, ensure we have proper JSON array format
                Content = Content.TrimStartAndEnd();
                if (!Content.StartsWith("["))
                {
                    // Try to find JSON array in the content
                    int32 StartPos = Content.Find("[");
                    if (StartPos != INDEX_NONE)
                    {
                        Content = Content.Mid(StartPos);
                    }
                    else
                    {
                        Content = TEXT("[") + Content;
                    }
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
                
                // Try direct parsing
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
            } // End of if (!Content.IsEmpty())
        } // End of if (JsonObject->TryGetArrayField...)
    } // End of if (FJsonSerializer::Deserialize...)
    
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