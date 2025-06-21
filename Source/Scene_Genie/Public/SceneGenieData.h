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
	ESceneGenieAssetType AssetType = ESceneGenieAssetType::Other;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Asset Data")
	TMap<FString, FString> CustomProperties;
	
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
	/** Process asset by type and extract all relevant properties */
	static TSharedPtr<FSceneGenieAssetData> ProcessAsset(const FAssetData& AssetData);
	
	/** Convert all assets to JSON format for LLM prompt */
	static FString ConvertAssetsToJson(const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets);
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
    Claude37SonnetThinking  UMETA(DisplayName = "Claude 3.7 Sonnet Thinking"),
    Claude37Sonnet         UMETA(DisplayName = "Claude 3.7 Sonnet"),
    Gemini25Pro            UMETA(DisplayName = "Gemini 2.5 Pro"),
    GPT41                  UMETA(DisplayName = "GPT 4.1"),
    OpenAIO3High           UMETA(DisplayName = "Open AI O3 High"),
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

    FLLMModelConfig() {}

    FLLMModelConfig(
        ELLMModel InModel,
        ELLMProvider InProvider,
        const FString& InModelId,
        const FString& InDisplayName,
        const FString& InApiEndpoint,
        float InTemperature = 0.7f,
        float InTopP = 0.95f,
        int32 InMaxTokens = 4096)
        : Model(InModel)
        , Provider(InProvider)
        , ModelId(InModelId)
        , DisplayName(InDisplayName)
        , ApiEndpoint(InApiEndpoint)
        , Temperature(InTemperature)
        , TopP(InTopP)
        , MaxTokens(InMaxTokens)
    {
    }

    /** Converts model config to JSON for API requests */
    TSharedPtr<FJsonObject> ToProviderSpecificJson(const FString& Prompt, const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets) const;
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

    /** Selected actor name */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FString SelectedActorName;

    /** Selected actor class type */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FString SelectedActorType;

    /** Selected actor position */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector SelectedActorPosition = FVector::ZeroVector;

    /** Selected actor bounds min */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector SelectedActorBoundsMin = FVector::ZeroVector;

    /** Selected actor bounds max */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    FVector SelectedActorBoundsMax = FVector::ZeroVector;

    /** Whether an actor is selected */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    bool bHasSelectedActor = false;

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

    /** Previously placed assets in this session (for relative placement) */
    UPROPERTY(BlueprintReadWrite, Category = "Context")
    TArray<FString> PlacedAssetIds;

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
    static FString GenerateSystemPrompt();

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