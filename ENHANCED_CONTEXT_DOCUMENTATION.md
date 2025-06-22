# Scene_Genie Enhanced Context System Documentation

## Overview

The Scene_Genie plugin has been enhanced to provide LLM models with comprehensive scene and asset information, enabling better understanding of the environment and more contextual asset placement decisions. The plugin now supports vision-capable LLMs with viewport screenshot integration.

## Vision-Enhanced LLM Integration

### Viewport Capture System
- **Automatic Screenshot**: Captures current viewport at 512x512 resolution
- **Base64 Encoding**: Converts image to base64 for API transmission
- **Selected Actor Tracking**: Identifies which selected actors are visible in viewport
- **Screen Position Mapping**: Records normalized screen positions (0-1) of visible actors

### Supported Vision Models
- **Claude 3.5 Sonnet (Vision)**: Anthropic's multimodal model
- **GPT-4 Vision**: OpenAI's vision-capable model
- **GPT-4o**: OpenAI's latest multimodal model
- **Gemini 2.0 Flash**: Google's fast vision model

### Viewport Context Benefits
1. **Visual Scene Understanding**: LLM can see actual composition, lighting, and style
2. **Spatial Relationships**: Direct visual assessment of object placement
3. **Style Matching**: Visual consistency with existing scene elements
4. **Depth Perception**: Understanding of foreground/background relationships
5. **Selected Actor Context**: Knows which actors user is focusing on

## Enhanced Asset Information

### Visual Properties (`FSceneGenieVisualProperties`)
- **dominantColors**: Array of dominant colors extracted from textures
- **visualStyle**: Categorization (Realistic, Stylized, LowPoly, Cartoon, etc.)
- **averageRoughness/Metallic**: Material property averages
- **hasTransparency/hasEmissive**: Special material features
- **maxTextureResolution**: Highest texture resolution used

### Semantic Information (`FSceneGenieSemanticInfo`)
- **usageContext**: Indoor/Outdoor/Both categorization
- **tags**: Descriptive tags (Modern, Medieval, Wood, Metal, etc.)
- **theme**: Overall theme (Modern, Medieval, SciFi, Fantasy)
- **humanScaleReference**: Size relative to human scale (1.0 = human-sized)
- **relatedAssets**: Assets that work well together
- **usageHint**: Natural language hint for asset usage

### Performance Metrics (`FSceneGeniePerformanceMetrics`)
- **vertexCount/triangleCount**: Geometric complexity
- **drawCalls**: Rendering cost
- **textureMemoryKB**: Memory footprint
- **lodCount/lodTriangleCounts**: LOD information for optimization

## Enhanced Scene Context

### Scene Composition (`FSceneGenieComposition`)
- **actorTypePositions**: Map of actor types to their positions
- **highDensityAreas**: Areas with many objects (avoid overcrowding)
- **focalPoints**: Important areas in the scene
- **sceneCenterOfMass**: Balance point of all objects
- **totalActorCount**: Overall scene complexity

### Environment Information (`FSceneGenieEnvironment`)
- **environmentType**: Indoor/Outdoor/Mixed classification
- **architecturalStyle**: Detected style (Modern, Medieval, SciFi)
- **sceneTheme**: Overall theme consistency
- **averageObjectScale**: Typical object size in scene
- **dominantMaterials**: Most used materials

### Lighting Information (`FSceneGenieLighting`)
- **timeOfDay**: Estimated from directional light angle
- **lightTypes/lightPositions**: All light sources
- **dominantLightColor**: Overall lighting tone
- **skyLightIntensity**: Ambient lighting level
- **fogDensity**: Atmospheric effects
- **activePostProcessEffects**: Visual effects (Bloom, AO, etc.)

### Performance State (`FSceneGeniePerformanceState`)
- **currentPolyCount/currentDrawCalls**: Current scene load
- **currentTextureMemoryMB**: Memory usage
- **targetPolyBudget/targetDrawCallBudget**: Performance limits
- **performanceTier**: Low/Medium/High/Ultra

## System Prompt Enhancements

The system prompt now includes:

1. **Asset Understanding**:
   - Visual consistency matching
   - Theme and style adherence
   - Performance-aware LOD selection

2. **Scene Composition Rules**:
   - Avoid overcrowding high-density areas
   - Maintain scene balance
   - Respect indoor/outdoor context

3. **Performance Guidelines**:
   - Stay within polygon budgets
   - Choose appropriate LODs
   - Consider draw call impact

## Usage Example

When an asset is dropped into Scene_Genie:
1. Basic metadata is extracted (existing behavior)
2. Visual properties are analyzed from materials/textures
3. Semantic information is inferred from naming conventions
4. Performance metrics are calculated from mesh data

When sending to LLM:
1. Current scene is analyzed for composition, environment, lighting
2. Performance state is calculated
3. All context is serialized to JSON
4. LLM receives comprehensive scene understanding

## Benefits

1. **Better Placement Decisions**: LLM understands spatial relationships and avoids overcrowding
2. **Visual Consistency**: Maintains style and theme coherence
3. **Performance Awareness**: Respects performance budgets
4. **Contextual Intelligence**: Places indoor/outdoor assets appropriately
5. **Scale Accuracy**: Uses human scale reference for realistic sizing
6. **Visual Scene Analysis**: Direct viewport understanding for better composition

## Viewport Capture Implementation

### Technical Details
1. **Capture Process**:
   - Reads pixels from active viewport using `ReadPixels`
   - Resizes to 512x512 using bilinear sampling
   - Converts to PNG format
   - Encodes as base64 string

2. **Actor Visibility Check**:
   - Uses viewport frustum culling
   - Checks if actor bounds intersect view frustum
   - Filters actors behind camera
   - Maps world positions to screen coordinates

3. **API Integration**:
   - Different formats for each provider:
     - Anthropic: `content` array with image type
     - OpenAI: `content` array with `image_url` type
     - Google: `parts` array with `inline_data`

4. **Performance Optimization**:
   - Only captures when using vision-capable models
   - Caches viewport client reference
   - Efficient image resizing algorithm

## Future Enhancements

Potential areas for further improvement:
- Color palette extraction from textures
- Automatic asset relationship discovery
- Scene mood/atmosphere detection
- Advanced material analysis
- Real-time performance profiling 