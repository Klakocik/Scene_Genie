#include "SceneGenieData.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/SecureHash.h"

// Static initialization
TArray<FLLMModelConfig> ULLMService::AvailableModels;
TMap<ELLMProvider, FString> ULLMService::ApiKeys;

void ULLMService::Initialize()
{
    // Add available models
    AvailableModels.Empty();

    // Claude 3.7 Sonnet Thinking
    AvailableModels.Add(FLLMModelConfig(
        ELLMModel::Claude37SonnetThinking,
        ELLMProvider::Anthropic,
        TEXT("claude-3-7-sonnet-20240808"),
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
        TEXT("claude-3-7-sonnet-20240808"),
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
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets)
{
    switch (ModelConfig.Provider)
    {
        case ELLMProvider::Anthropic:
            return CreateAnthropicApiRequest(ModelConfig, Prompt, Assets);
        case ELLMProvider::OpenAI:
            return CreateOpenAIApiRequest(ModelConfig, Prompt, Assets);
        case ELLMProvider::Google:
            return CreateGoogleApiRequest(ModelConfig, Prompt, Assets);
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
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");
    HttpRequest->SetURL(ModelConfig.ApiEndpoint);
    HttpRequest->SetHeader("Content-Type", "application/json");
    HttpRequest->SetHeader("x-api-key", GetApiKey(ELLMProvider::Anthropic)); // Use secure API key retrieval
    HttpRequest->SetHeader("anthropic-version", "2023-06-01");

    // Generate system prompt with asset information
    FString SystemPrompt = FString::Printf(
        TEXT("You are a Scene Generation Assistant for Unreal Engine. Your task is to generate a scene based on the user's prompt and the assets available.\n\n")
        TEXT("Available actions: place_asset, rotate_asset, set_scale, group_assets, add_lighting, apply_material\n\n")
        TEXT("Each action should have appropriate parameters. Return your actions as a JSON array.")
    );

    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Construct the JSON payload
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    JsonPayload->SetStringField("model", ModelConfig.ModelId);
    
    // Add system prompt as top-level parameter for Claude API
    JsonPayload->SetStringField("system", SystemPrompt);
    
    TArray<TSharedPtr<FJsonValue>> MessagesArray;
    
    // Add user message with prompt and assets info
    TSharedPtr<FJsonObject> UserMessage = MakeShared<FJsonObject>();
    UserMessage->SetStringField("role", "user");
    UserMessage->SetStringField("content", Prompt + TEXT("\n\nHere are the available assets:\n") + AssetsJson);
    MessagesArray.Add(MakeShared<FJsonValueObject>(UserMessage));
    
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
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");
    HttpRequest->SetURL(ModelConfig.ApiEndpoint);
    HttpRequest->SetHeader("Content-Type", "application/json");
    HttpRequest->SetHeader("Authorization", FString::Printf(TEXT("Bearer %s"), *GetApiKey(ELLMProvider::OpenAI)));

    // Generate system prompt
    FString SystemPrompt = FString::Printf(
        TEXT("You are a Scene Generation Assistant for Unreal Engine. Your task is to generate a scene based on the user's prompt and the assets available.\n\n")
        TEXT("Available actions: place_asset, rotate_asset, set_scale, group_assets, add_lighting, apply_material\n\n")
        TEXT("Each action should have appropriate parameters. Return your actions as a JSON array.")
    );
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
    // Construct the JSON payload
    TSharedPtr<FJsonObject> JsonPayload = MakeShared<FJsonObject>();
    JsonPayload->SetStringField("model", ModelConfig.ModelId);
    
    TArray<TSharedPtr<FJsonValue>> MessagesArray;
    
    // Add system message
    TSharedPtr<FJsonObject> SystemMessage = MakeShared<FJsonObject>();
    SystemMessage->SetStringField("role", "system");
    SystemMessage->SetStringField("content", SystemPrompt);
    MessagesArray.Add(MakeShared<FJsonValueObject>(SystemMessage));
    
    // Add user message with prompt and assets info
    TSharedPtr<FJsonObject> UserMessage = MakeShared<FJsonObject>();
    UserMessage->SetStringField("role", "user");
    UserMessage->SetStringField("content", Prompt + TEXT("\n\nHere are the available assets:\n") + AssetsJson);
    MessagesArray.Add(MakeShared<FJsonValueObject>(UserMessage));
    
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

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ULLMService::CreateGoogleApiRequest(
    const FLLMModelConfig& ModelConfig,
    const FString& Prompt,
    const TArray<TSharedPtr<FSceneGenieAssetData>>& Assets)
{
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetVerb("POST");

    // Append API key to URL
    FString FullUrl = FString::Printf(TEXT("%s?key=%s"), *ModelConfig.ApiEndpoint, *GetApiKey(ELLMProvider::Google));
    HttpRequest->SetURL(FullUrl);
    HttpRequest->SetHeader("Content-Type", "application/json");

    // Generate system prompt
    FString SystemPrompt = FString::Printf(
        TEXT("You are a Scene Generation Assistant for Unreal Engine. Your task is to generate a scene based on the user's prompt and the assets available.\n\n")
        TEXT("Available actions: place_asset, rotate_asset, set_scale, group_assets, add_lighting, apply_material\n\n")
        TEXT("Each action should have appropriate parameters. Return your actions as a JSON array.")
    );
    
    // Create asset descriptions
    FString AssetsJson = USceneGenieAssetProcessor::ConvertAssetsToJson(Assets);
    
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
    UserPart->SetStringField("parts", Prompt + TEXT("\n\nHere are the available assets:\n") + AssetsJson);
    ContentsArray.Add(MakeShared<FJsonValueObject>(UserPart));
    
    JsonPayload->SetArrayField("contents", ContentsArray);
    
    // Generation config
    TSharedPtr<FJsonObject> GenerationConfig = MakeShared<FJsonObject>();
    GenerationConfig->SetNumberField("temperature", ModelConfig.Temperature);
    GenerationConfig->SetNumberField("topP", ModelConfig.TopP);
    GenerationConfig->SetNumberField("maxOutputTokens", ModelConfig.MaxTokens);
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
        if (JsonObject->TryGetArrayField("content", ContentArray) && ContentArray->Num() > 0)
        {
            FString Content;
            const TSharedPtr<FJsonObject>* ContentObj = nullptr;
            if ((*ContentArray)[0]->TryGetObject(ContentObj) && ContentObj != nullptr)
            {
                if ((*ContentObj)->TryGetStringField("text", Content))
                {
                    // Find JSON array in the content
                    int32 StartPos = Content.Find("[");
                    int32 EndPos = Content.FindLastCharByPredicate([](TCHAR C) { return C == ']'; });

                    if (StartPos != INDEX_NONE && EndPos != INDEX_NONE && EndPos > StartPos)
                    {
                        FString ActionsJson = Content.Mid(StartPos, EndPos - StartPos + 1);
                        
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
                                    if (ActionObject->TryGetStringField("ActionName", ActionName) || 
                                        ActionObject->TryGetStringField("actionName", ActionName) ||
                                        ActionObject->TryGetStringField("action", ActionName))
                                    {
                                        FSceneGenieAction Action(ActionName);
                                        
                                        // Extract parameters
                                        const TSharedPtr<FJsonObject>* ParamsObject;
                                        if (ActionObject->TryGetObjectField("Parameters", ParamsObject) || 
                                            ActionObject->TryGetObjectField("parameters", ParamsObject))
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
        if (JsonObject->TryGetArrayField("choices", ChoicesArray) && ChoicesArray->Num() > 0)
        {
            const TSharedPtr<FJsonObject>* MessageObject;
            if ((*ChoicesArray)[0]->AsObject()->TryGetObjectField("message", MessageObject))
            {
                FString Content;
                if ((*MessageObject)->TryGetStringField("content", Content))
                {
                    // Find JSON array in the content
                    int32 StartPos = Content.Find("[");
                    int32 EndPos = Content.FindLastCharByPredicate([](TCHAR C) { return C == ']'; });

                    if (StartPos != INDEX_NONE && EndPos != INDEX_NONE && EndPos > StartPos)
                    {
                        FString ActionsJson = Content.Mid(StartPos, EndPos - StartPos + 1);
                        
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
                                    if (ActionObject->TryGetStringField("ActionName", ActionName) || 
                                        ActionObject->TryGetStringField("actionName", ActionName) ||
                                        ActionObject->TryGetStringField("action", ActionName))
                                    {
                                        FSceneGenieAction Action(ActionName);
                                        
                                        // Extract parameters
                                        const TSharedPtr<FJsonObject>* ParamsObject;
                                        if (ActionObject->TryGetObjectField("Parameters", ParamsObject) || 
                                            ActionObject->TryGetObjectField("parameters", ParamsObject))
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
    
    return Actions;
}

TArray<FSceneGenieAction> ULLMService::ParseGoogleApiResponse(const FString& Response)
{
    TArray<FSceneGenieAction> Actions;
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Response);

    if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
    {
        // Extract content from Google's response
        const TArray<TSharedPtr<FJsonValue>>* CandidatesArray;
        if (JsonObject->TryGetArrayField("candidates", CandidatesArray) && CandidatesArray->Num() > 0)
        {
            const TArray<TSharedPtr<FJsonValue>>* PartsArray;
            if ((*CandidatesArray)[0]->AsObject()->TryGetArrayField("content", PartsArray) && PartsArray->Num() > 0)
            {
                FString Text;
                if ((*PartsArray)[0]->AsObject()->TryGetStringField("text", Text))
                {
                    // Find JSON array in the content
                    int32 StartPos = Text.Find("[");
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
                                    if (ActionObject->TryGetStringField("ActionName", ActionName) || 
                                        ActionObject->TryGetStringField("actionName", ActionName) ||
                                        ActionObject->TryGetStringField("action", ActionName))
                                    {
                                        FSceneGenieAction Action(ActionName);
                                        
                                        // Extract parameters
                                        const TSharedPtr<FJsonObject>* ParamsObject;
                                        if (ActionObject->TryGetObjectField("Parameters", ParamsObject) || 
                                            ActionObject->TryGetObjectField("parameters", ParamsObject))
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