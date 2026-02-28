#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "HttpModule.h"
#include "Templates/SharedPointerInternals.h" // For ESPMode
#include "UObject/ObjectMacros.h"
#include "AssetRegistry/AssetData.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "SceneGenieData.generated.h"

/**
 * Enum defining different asset types for Scene Genie to handle
 */
UENUM(BlueprintType)
enum class ESceneGenieAssetType : uint8
{
	StaticMesh      UMETA(DisplayName = "Static Mesh"),
	SkeletalMesh    UMETA(DisplayName = "Skeletal Mesh"),
	Animation       UMETA(DisplayName = "Animation"),
	Texture         UMETA(DisplayName = "Texture"),
	Material        UMETA(DisplayName = "Material"),
	ParticleSystem  UMETA(DisplayName = "Particle System"),
	Blueprint       UMETA(DisplayName = "Blueprint"),
	SoundCue        UMETA(DisplayName = "Sound Cue"),
	LevelSequence   UMETA(DisplayName = "Level Sequence"),
	Niagara         UMETA(DisplayName = "Niagara System"),
	Landscape       UMETA(DisplayName = "Landscape"),
	Other           UMETA(DisplayName = "Other")
};

/**
 * Enum for visual style classification
 */
UENUM(BlueprintType)
enum class ESceneGenieVisualStyle : uint8
{
	Realistic       UMETA(DisplayName = "Realistic"),
	Stylized        UMETA(DisplayName = "Stylized"),
	LowPoly         UMETA(DisplayName = "Low Poly"),
	Cartoon         UMETA(DisplayName = "Cartoon"),
	SciFi           UMETA(DisplayName = "Sci-Fi"),
	Fantasy         UMETA(DisplayName = "Fantasy"),
	Modern          UMETA(DisplayName = "Modern"),
	Medieval        UMETA(DisplayName = "Medieval"),
	Unknown         UMETA(DisplayName = "Unknown")
};

/**
 * Enum for asset usage context
 */
UENUM(BlueprintType)
enum class ESceneGenieUsageContext : uint8
{
	Indoor          UMETA(DisplayName = "Indoor"),
	Outdoor         UMETA(DisplayName = "Outdoor"),
	Both            UMETA(DisplayName = "Indoor/Outdoor"),
	Architectural   UMETA(DisplayName = "Architectural"),
	Prop            UMETA(DisplayName = "Prop"),
	Vegetation      UMETA(DisplayName = "Vegetation"),
	Character       UMETA(DisplayName = "Character"),
	Vehicle         UMETA(DisplayName = "Vehicle"),
	Furniture       UMETA(DisplayName = "Furniture"),
	Unknown         UMETA(DisplayName = "Unknown")
};

/**
 * Enhanced visual properties for assets
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieVisualProperties
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	TArray<FLinearColor> DominantColors;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	ESceneGenieVisualStyle VisualStyle = ESceneGenieVisualStyle::Unknown;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	float AverageRoughness = 0.5f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	float AverageMetallic = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	bool bHasTransparency = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	bool bHasEmissive = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Visual")
	int32 MaxTextureResolution = 0;

	/** Convert to JSON */
	TSharedPtr<FJsonObject> ToJson() const;
};

/**
 * Semantic information about assets
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieSemanticInfo
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	ESceneGenieUsageContext UsageContext = ESceneGenieUsageContext::Unknown;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	TArray<FString> Tags;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	FString Theme;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	float HumanScaleReference = 1.0f; // Relative to human height (1.8m)

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	TArray<FString> RelatedAssets;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Semantic")
	FString UsageHint;

	/** Convert to JSON */
	TSharedPtr<FJsonObject> ToJson() const;
};

/**
 * Performance metrics for assets
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGeniePerformanceMetrics
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	int32 VertexCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	int32 TriangleCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	int32 DrawCalls = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	int32 TextureMemoryKB = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	int32 LODCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Performance")
	TArray<int32> LODTriangleCounts;

	/** Convert to JSON */
	TSharedPtr<FJsonObject> ToJson() const;
};

/**
 * Base struct for storing common asset properties
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieAssetData
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FAssetData AssetData;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FString AssetName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FString AssetPath;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	UClass* AssetClass = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FVector BoxExtent = FVector::ZeroVector;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FVector PivotOffset = FVector::ZeroVector; // Offset from bounding box center to pivot
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FString ThumbnailBase64; // Base64 encoded thumbnail image
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	bool bIsFallbackThumbnail = false; // Flag to indicate if the thumbnail is a fallback placeholder
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	ESceneGenieAssetType AssetType = ESceneGenieAssetType::Other;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	TMap<FString, FString> CustomProperties;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FSceneGenieVisualProperties VisualProperties;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FSceneGenieSemanticInfo SemanticInfo;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	FSceneGeniePerformanceMetrics PerformanceMetrics;
	
	// Whether the asset has a root motion (for skeletal meshes with animations)
	bool bHasRootMotion = false;
	
	/** Generate JSON representation of this asset for LLM prompt */
	virtual TSharedPtr<FJsonObject> ToJson() const;

	virtual ~FSceneGenieAssetData() = default;
};

/**
 * Static Mesh specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieStaticMeshData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Static Mesh Data")
	int32 NumTriangles = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Static Mesh Data")
	int32 NumLODs = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Static Mesh Data")
	FVector BoundingSphereRadius = FVector::ZeroVector;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Static Mesh Data")
	TArray<FString> MaterialSlots;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Static Mesh Data")
	bool bHasCollision = false;
	
	/** Generate JSON representation for static mesh */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieStaticMeshData() = default;
};

/**
 * Skeletal Mesh specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieSkeletalMeshData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skeletal Mesh Data")
	int32 NumBones = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skeletal Mesh Data")
	TArray<FString> BoneNames;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skeletal Mesh Data")
	TArray<FString> MaterialSlots;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skeletal Mesh Data")
	bool bHasRootMotion = false;
	
	/** Generate JSON representation for skeletal mesh */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieSkeletalMeshData() = default;
};

/**
 * Animation specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieAnimationData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Animation Data")
	float Duration = 0.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Animation Data")
	bool bIsLooping = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Animation Data")
	FString AnimType; // e.g. "Sequence", "Montage", "BlendSpace"
	
	/** Generate JSON representation for animation */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieAnimationData() = default;
};

/**
 * Texture specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieTextureData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Texture Data")
	int32 SizeX = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Texture Data")
	int32 SizeY = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Texture Data")
	FString TextureType; // e.g. "2D", "Cubemap", "Array"
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Texture Data")
	FString Format; // e.g. "BC1", "BC7", "R8G8B8A8"
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Texture Data")
	bool bHasAlphaChannel = false;
	
	/** Generate JSON representation for texture */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieTextureData() = default;
};

/**
 * Material specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieMaterialData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Data")
	bool bIsTwoSided = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Data")
	TArray<FString> TextureParameters;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Data")
	TMap<FString, float> ScalarParameters;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Material Data")
	TMap<FString, FLinearColor> VectorParameters;
	
	/** Generate JSON representation for material */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieMaterialData() = default;
};

/**
 * Blueprint specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieBlueprintData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Blueprint Data")
	FString ParentClass;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Blueprint Data")
	TArray<FString> Components;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Blueprint Data")
	bool bHasConstructionScript = false;
	
	/** Generate JSON representation for blueprint */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieBlueprintData() = default;
};

/**
 * Particle system specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieParticleSystemData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Particle System Data")
	int32 NumEmitters = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Particle System Data")
	float Duration = 0.0f;
	
	/** Generate JSON representation for particle system */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieParticleSystemData() = default;
};

/**
 * Niagara system specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieNiagaraSystemData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Niagara System Data")
	int32 NumEmitters = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Niagara System Data")
	TArray<FString> EmitterNames;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Niagara System Data")
	bool bHasGPUComputation = false;
	
	/** Generate JSON representation for Niagara system */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieNiagaraSystemData() = default;
};

/**
 * Level sequence specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieLevelSequenceData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Sequence Data")
	float Duration = 0.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Sequence Data")
	int32 NumTracks = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Sequence Data")
	int32 NumBindings = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Level Sequence Data")
	FString FrameRate;
	
	/** Generate JSON representation for level sequence */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieLevelSequenceData() = default;
};

/**
 * Sound cue specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieSoundCueData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sound Cue Data")
	float Duration = 0.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sound Cue Data")
	float VolumeMultiplier = 1.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sound Cue Data")
	float PitchMultiplier = 1.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sound Cue Data")
	bool bIsLooping = false;
	
	/** Generate JSON representation for sound cue */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieSoundCueData() = default;
};

/**
 * Landscape specific data structure
 */
USTRUCT(BlueprintType)
struct FSceneGenieLandscapeData : public FSceneGenieAssetData
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Landscape Data")
	int32 SizeX = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Landscape Data")
	int32 SizeY = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Landscape Data")
	int32 ComponentSizeQuads = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Landscape Data")
	int32 NumComponents = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Landscape Data")
	TArray<FString> MaterialLayers;
	
	/** Generate JSON representation for landscape */
	virtual TSharedPtr<FJsonObject> ToJson() const override;

	virtual ~FSceneGenieLandscapeData() = default;
};

/**
 * Helper class for asset processing operations
 */
UCLASS()
class SCENE_GENIE_API USceneGenieAssetProcessor : public UObject
{
	GENERATED_BODY()
	
public:
	/** Thumbnail generation result */
	struct FThumbnailResult
	{
		FString Base64Data;
		bool bIsFallback;
		
		FThumbnailResult() : bIsFallback(false) {}
		FThumbnailResult(const FString& InData, bool bInIsFallback) 
			: Base64Data(InData), bIsFallback(bInIsFallback) {}
	};
	
	/** Process asset by type and extract all relevant properties */
	static TSharedPtr<FSceneGenieAssetData> ProcessAsset(const FAssetData& AssetData);
	
	/** Convert all assets to JSON format for LLM prompt */
	static FString ConvertAssetsToJson(const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets);
	
	/** Generate thumbnail for asset and encode to base64 */
	static FString GenerateAssetThumbnail(const FAssetData& AssetData);
	
	/** Generate thumbnail with caching support */
	static FString GenerateAssetThumbnailWithCache(const FAssetData& AssetData);
	
	/** Generate thumbnail directly from texture data */
	static FString GenerateTextureDirectThumbnail(class UTexture2D* Texture);
	
	/** Generate thumbnail using UE5's native thumbnail system */
	static FString GenerateUE5NativeThumbnail(const FAssetData& AssetData);
	
	/** Generate thumbnail using engine's native thumbnail renderers (like Content Browser) */
	static FString GenerateEngineStyleThumbnail(const FAssetData& AssetData);
	
	/** Generate thumbnail for static mesh */
	static FString GenerateStaticMeshThumbnail(class UStaticMesh* StaticMesh);
	
	/** Generate thumbnail for skeletal mesh */
	static FString GenerateSkeletalMeshThumbnail(class USkeletalMesh* SkeletalMesh);
	
	/** Convert pixel array to Base64 encoded PNG */
	static FString ConvertPixelsToBase64(const TArray<FColor>& PixelData, int32 Width, int32 Height);
	
	/** Generate fallback thumbnail for assets without proper renderer */
	static FString GenerateFallbackThumbnail(const FAssetData& AssetData);
	
	/** Get color associated with asset type for fallback thumbnails */
	static FLinearColor GetAssetTypeColor(const FAssetData& AssetData);
	
	/** Debug function to log thumbnail generation settings for troubleshooting */
	static void LogThumbnailGenerationSettings(const FString& AssetName, float TargetDistance, float Radius, const FVector& ViewLocation);
	
	/** Cache management functions */
	static void InitializeThumbnailCache();
	static void ClearThumbnailCache();
	static void CleanupExpiredCache();
	static void RemoveAssetFromCache(const FString& AssetPath);
	static void SetCacheSettings(int32 MaxCacheSize, float CacheExpirationMinutes);
	
private:
	/** Cache data structures */
	struct FThumbnailCacheEntry
	{
		FString ThumbnailBase64;
		FDateTime CreationTime;
		FDateTime LastAccessTime;
		int32 AccessCount;
		
		FThumbnailCacheEntry()
			: CreationTime(FDateTime::Now())
			, LastAccessTime(FDateTime::Now())
			, AccessCount(1)
		{}
		
		FThumbnailCacheEntry(const FString& InThumbnail)
			: ThumbnailBase64(InThumbnail)
			, CreationTime(FDateTime::Now())
			, LastAccessTime(FDateTime::Now())
			, AccessCount(1)
		{}
		
		void UpdateAccess()
		{
			LastAccessTime = FDateTime::Now();
			AccessCount++;
		}
		
		bool IsExpired(float ExpirationMinutes) const
		{
			FTimespan Age = FDateTime::Now() - CreationTime;
			return Age.GetTotalMinutes() > ExpirationMinutes;
		}
	};
	
	static TMap<FString, FThumbnailCacheEntry> ThumbnailCache;
	static int32 MaxCacheSize;
	static float CacheExpirationMinutes;
	static bool bCacheInitialized;
	
	/** Internal cache management */
	static void EvictLeastRecentlyUsed();
	static void ValidateCacheSize();
};

USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieRequestPayload
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Scene Genie")
	FString UserPrompt;

	UPROPERTY(BlueprintReadWrite, Category = "Scene Genie")
	TArray<FString> AvailableActions;

	// Cannot use UPROPERTY with TSharedPtr - not supported by reflection system
	TArray<TSharedPtr<FSceneGenieAssetData>> ProcessedAssets;
	
	/** Convert payload to JSON for LLM API request */
	FString ToJson() const;
}; 

/**
 * Action received from the Scene Genie server
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieAction
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Scene Genie")
    FString ActionName;

    UPROPERTY(BlueprintReadWrite, Category = "Scene Genie")
    TMap<FString, FString> Parameters;

    /** Default constructor */
    FSceneGenieAction() {}

    /** Constructor with action name */
    FSceneGenieAction(const FString& InActionName)
        : ActionName(InActionName)
    {
    }
}; 

/**
 * Enum defining different LLM providers
 */
UENUM(BlueprintType)
enum class ELLMProvider : uint8
{
    Anthropic    UMETA(DisplayName = "Anthropic (Claude)"),
    OpenAI       UMETA(DisplayName = "OpenAI"),
    Google       UMETA(DisplayName = "Google (Gemini)"),
    Unknown      UMETA(DisplayName = "Unknown")
};

/**
 * Enum defining different LLM models
 */
UENUM(BlueprintType)
enum class ELLMModel : uint8
{
    Claude4SonnetThinking  UMETA(DisplayName = "Claude 3.7 Sonnet Thinking"),
    Claude4Sonnet         UMETA(DisplayName = "Claude 3.7 Sonnet"),
    Gemini25Pro            UMETA(DisplayName = "Gemini 2.5 Pro"),
    GPT41                  UMETA(DisplayName = "GPT 4.1"),
    OpenAIO3High           UMETA(DisplayName = "Open AI O3 Mini"),
    Unknown                UMETA(DisplayName = "Unknown")
};

/**
 * Structure for LLM model configuration
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FLLMModelConfig
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    ELLMModel Model = ELLMModel::Unknown;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    ELLMProvider Provider = ELLMProvider::Unknown;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    FString ModelId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    FString ApiEndpoint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    float Temperature = 0.7f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    float TopP = 0.95f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    int32 MaxTokens = 4096;

    /** Thinking budget for Anthropic thinking models (only used for thinking models) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM")
    int32 ThinkingBudget = 5000;

    FLLMModelConfig() {}

    FLLMModelConfig(
        ELLMModel InModel,
        ELLMProvider InProvider,
        const FString& InModelId,
        const FString& InDisplayName,
        const FString& InApiEndpoint,
        float InTemperature = 0.7f,
        float InTopP = 0.95f,
        int32 InMaxTokens = 4096,
        int32 InThinkingBudget = 5000)
        : Model(InModel)
        , Provider(InProvider)
        , ModelId(InModelId)
        , DisplayName(InDisplayName)
        , ApiEndpoint(InApiEndpoint)
        , Temperature(InTemperature)
        , TopP(InTopP)
        , MaxTokens(InMaxTokens)
        , ThinkingBudget(InThinkingBudget)
    {
    }

    /** Converts model config to JSON for API requests */
    TSharedPtr<FJsonObject> ToProviderSpecificJson(const FString& Prompt, const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets) const;
};

/**
 * Vector array wrapper for reflection system compatibility
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieVectorArray
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite, Category = "Composition")
    TArray<FVector> Positions;
};

/**
 * Minimal actor info for viewport-visible actors only
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieMinimalActorInfo
{
    GENERATED_BODY()

    /** Actor class name (e.g., "StaticMeshActor", "BP_Chair_C") */
    UPROPERTY(BlueprintReadWrite, Category = "Actor")
    FString ActorClass;

    /** Actor display name */
    UPROPERTY(BlueprintReadWrite, Category = "Actor")
    FString ActorName;

    /** Actor world position */
    UPROPERTY(BlueprintReadWrite, Category = "Actor")
    FVector Location = FVector::ZeroVector;

    /** Actor bounding box size */
    UPROPERTY(BlueprintReadWrite, Category = "Actor")
    FVector BoxSize = FVector::ZeroVector;
};

/**
 * Optimized scene composition with only viewport-visible actors
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieComposition
{
    GENERATED_BODY()

    /** Only actors visible in current viewport */
    UPROPERTY(BlueprintReadWrite, Category = "Composition")
    TArray<FSceneGenieMinimalActorInfo> ViewportActors;

    /** Scene center of mass (for general reference) */
    UPROPERTY(BlueprintReadWrite, Category = "Composition")
    FVector SceneCenterOfMass = FVector::ZeroVector;

    /** Total visible actor count */
    UPROPERTY(BlueprintReadWrite, Category = "Composition")
    int32 VisibleActorCount = 0;

    /** Convert to JSON */
    FString ToJson() const;
};

/**
 * Environment information
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieEnvironment
{
    GENERATED_BODY()

    /** Whether scene is indoor, outdoor, or mixed */
    UPROPERTY(BlueprintReadWrite, Category = "Environment")
    FString EnvironmentType = TEXT("Unknown");

    /** Detected architectural style */
    UPROPERTY(BlueprintReadWrite, Category = "Environment")
    FString ArchitecturalStyle = TEXT("Unknown");

    /** Overall scene theme */
    UPROPERTY(BlueprintReadWrite, Category = "Environment")
    FString SceneTheme = TEXT("Unknown");

    /** Average object scale in the scene */
    UPROPERTY(BlueprintReadWrite, Category = "Environment")
    float AverageObjectScale = 1.0f;

    /** Dominant materials in scene */
    UPROPERTY(BlueprintReadWrite, Category = "Environment")
    TArray<FString> DominantMaterials;

    /** Convert to JSON */
    FString ToJson() const;
};

/**
 * Lighting and atmosphere information
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieLighting
{
    GENERATED_BODY()

    /** Time of day (0-24) */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    float TimeOfDay = 12.0f;

    /** Light source information */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    TArray<FString> LightTypes;

    /** Light positions */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    TArray<FVector> LightPositions;

    /** Dominant light color */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    FLinearColor DominantLightColor = FLinearColor::White;

    /** Sky light intensity */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    float SkyLightIntensity = 1.0f;

    /** Fog density */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    float FogDensity = 0.0f;

    /** Active post-process effects */
    UPROPERTY(BlueprintReadWrite, Category = "Lighting")
    TArray<FString> ActivePostProcessEffects;

    /** Convert to JSON */
    FString ToJson() const;
};

/**
 * Performance state information
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGeniePerformanceState
{
    GENERATED_BODY()

    /** Current total polygon count in scene */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    int32 CurrentPolyCount = 0;

    /** Current draw call count */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    int32 CurrentDrawCalls = 0;

    /** Current texture memory usage (MB) */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    float CurrentTextureMemoryMB = 0.0f;

    /** Target performance budget */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    int32 TargetPolyBudget = 1000000;

    /** Target draw call budget */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    int32 TargetDrawCallBudget = 5000;

    /** Performance tier (Low, Medium, High, Ultra) */
    UPROPERTY(BlueprintReadWrite, Category = "Performance")
    FString PerformanceTier = TEXT("High");

    /** Convert to JSON */
    FString ToJson() const;
};

/**
 * Information about a selected actor
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieSelectedActorInfo
{
    GENERATED_BODY()

    /** Actor name/label */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FString Name;

    /** Actor class type */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FString Type;

    /** Actor position */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FVector Position = FVector::ZeroVector;

    /** Actor bounds min */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FVector BoundsMin = FVector::ZeroVector;

    /** Actor bounds max */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FVector BoundsMax = FVector::ZeroVector;

    /** Pivot offset from bounds center */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FVector PivotOffset = FVector::ZeroVector;
    
    /** Actor rotation */
    UPROPERTY(BlueprintReadWrite, Category = "Selected Actor")
    FRotator Rotation = FRotator::ZeroRotator;

    /** Convert to JSON */
    TSharedPtr<FJsonObject> ToJson() const
    {
        TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
        JsonObject->SetStringField("name", Name);
        JsonObject->SetStringField("type", Type);
        
        TSharedPtr<FJsonObject> PosObj = MakeShared<FJsonObject>();
        PosObj->SetNumberField("x", FMath::RoundToFloat(Position.X * 100.0f) / 100.0f);
        PosObj->SetNumberField("y", FMath::RoundToFloat(Position.Y * 100.0f) / 100.0f);
        PosObj->SetNumberField("z", FMath::RoundToFloat(Position.Z * 100.0f) / 100.0f);
        JsonObject->SetObjectField("position", PosObj);
        
        TSharedPtr<FJsonObject> BoundsMinObj = MakeShared<FJsonObject>();
        BoundsMinObj->SetNumberField("x", FMath::RoundToFloat(BoundsMin.X * 100.0f) / 100.0f);
        BoundsMinObj->SetNumberField("y", FMath::RoundToFloat(BoundsMin.Y * 100.0f) / 100.0f);
        BoundsMinObj->SetNumberField("z", FMath::RoundToFloat(BoundsMin.Z * 100.0f) / 100.0f);
        JsonObject->SetObjectField("boundsMin", BoundsMinObj);
        
        TSharedPtr<FJsonObject> BoundsMaxObj = MakeShared<FJsonObject>();
        BoundsMaxObj->SetNumberField("x", FMath::RoundToFloat(BoundsMax.X * 100.0f) / 100.0f);
        BoundsMaxObj->SetNumberField("y", FMath::RoundToFloat(BoundsMax.Y * 100.0f) / 100.0f);
        BoundsMaxObj->SetNumberField("z", FMath::RoundToFloat(BoundsMax.Z * 100.0f) / 100.0f);
        JsonObject->SetObjectField("boundsMax", BoundsMaxObj);
        
        TSharedPtr<FJsonObject> PivotObj = MakeShared<FJsonObject>();
        PivotObj->SetNumberField("x", FMath::RoundToFloat(PivotOffset.X * 100.0f) / 100.0f);
        PivotObj->SetNumberField("y", FMath::RoundToFloat(PivotOffset.Y * 100.0f) / 100.0f);
        PivotObj->SetNumberField("z", FMath::RoundToFloat(PivotOffset.Z * 100.0f) / 100.0f);
        JsonObject->SetObjectField("pivotOffset", PivotObj);
        
        TSharedPtr<FJsonObject> RotationObj = MakeShared<FJsonObject>();
        RotationObj->SetNumberField("pitch", FMath::RoundToFloat(Rotation.Pitch * 100.0f) / 100.0f);
        RotationObj->SetNumberField("yaw", FMath::RoundToFloat(Rotation.Yaw * 100.0f) / 100.0f);
        RotationObj->SetNumberField("roll", FMath::RoundToFloat(Rotation.Roll * 100.0f) / 100.0f);
        JsonObject->SetObjectField("rotation", RotationObj);
        
        return JsonObject;
    }
};

/**
 * Structure for scene context information
 */
USTRUCT(BlueprintType)
struct SCENE_GENIE_API FSceneGenieContext
{
    GENERATED_BODY()

    /** Viewport camera position */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector CameraPosition = FVector::ZeroVector;

    /** Viewport camera forward direction */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector CameraDirection = FVector::ForwardVector;

    /** Viewport camera up vector */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector CameraUp = FVector::UpVector;

    /** Information about all selected actors */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    TArray<FSceneGenieSelectedActorInfo> SelectedActors;

    /** Whether landscape exists in the level */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    bool bHasLandscape = false;

    /** Sample points on the landscape for height reference */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    TArray<FVector> LandscapeHeightSamples;

    /** World bounds of the current level */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector WorldBoundsMin = FVector::ZeroVector;

    /** World bounds of the current level */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector WorldBoundsMax = FVector::ZeroVector;

    /** Enhanced scene composition information */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FSceneGenieComposition Composition;

    /** Enhanced environment information */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FSceneGenieEnvironment Environment;

    /** Enhanced lighting information */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FSceneGenieLighting Lighting;

    /** Performance state */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FSceneGeniePerformanceState Performance;

    /** Viewport information */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    float ViewportFOV = 90.0f;

    /** Viewport aspect ratio */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    float ViewportAspectRatio = 1.777f; // 16:9

    /** Grid snap size */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    float GridSnapSize = 10.0f;

    /** Viewport screenshot as base64 encoded string (256x256) */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FString ViewportScreenshotBase64;

    /** Selected actors that are visible in the viewport screenshot */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    TArray<FString> VisibleSelectedActors;

    /** Bounds of selected actors in screen space for visual reference */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    TMap<FString, FVector2D> SelectedActorScreenPositions;

    /** Convert context to JSON string */
    FString ToJson() const;
};

/**
 * Helper class for LLM operations
 */
UCLASS()
class SCENE_GENIE_API ULLMService : public UObject
{
    GENERATED_BODY()

public:
    /** Initialize the service with available models */
    static void Initialize();

    /** Generate unified system prompt for all LLM providers */
    static FString GenerateSystemPrompt(const FSceneGenieContext& Context);

    /** Get all available LLM models */
    static const TArray<FLLMModelConfig>& GetAvailableModels();

    /** Get model configuration by model type */
    static const FLLMModelConfig* GetModelConfig(ELLMModel Model);

    /** Create API request based on model and prompt */
    static TSharedRef<IHttpRequest, ESPMode::ThreadSafe> CreateApiRequest(
        const FLLMModelConfig& ModelConfig, 
        const FString& Prompt,
        const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
        const FSceneGenieContext& Context = FSceneGenieContext());

    /** Parse API response based on provider */
    static TArray<FSceneGenieAction> ParseApiResponse(
        const FLLMModelConfig& ModelConfig,
        const FString& Response);

    /** Get API key for a specific provider */
    static FString GetApiKey(ELLMProvider Provider);
    
    /** Set API key for a specific provider */
    static void SetApiKey(ELLMProvider Provider, const FString& ApiKey);

private:
    /** Available LLM models */
    static TArray<FLLMModelConfig> AvailableModels;

    /** API keys for different providers */
    static TMap<ELLMProvider, FString> ApiKeys;

    /** Create Anthropic API request */
    static TSharedRef<IHttpRequest, ESPMode::ThreadSafe> CreateAnthropicApiRequest(
        const FLLMModelConfig& ModelConfig,
        const FString& Prompt,
        const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
        const FSceneGenieContext& Context);

    /** Create OpenAI API request */
    static TSharedRef<IHttpRequest, ESPMode::ThreadSafe> CreateOpenAIApiRequest(
        const FLLMModelConfig& ModelConfig,
        const FString& Prompt,
        const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
        const FSceneGenieContext& Context);

    /** Create Google API request */
    static TSharedRef<IHttpRequest, ESPMode::ThreadSafe> CreateGoogleApiRequest(
        const FLLMModelConfig& ModelConfig,
        const FString& Prompt,
        const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets,
        const FSceneGenieContext& Context);

    /** Parse Anthropic API response */
    static TArray<FSceneGenieAction> ParseAnthropicApiResponse(const FString& Response);

    /** Parse OpenAI API response */
    static TArray<FSceneGenieAction> ParseOpenAIApiResponse(const FString& Response);

    /** Parse Google API response */
    static TArray<FSceneGenieAction> ParseGoogleApiResponse(const FString& Response);
}; 