# Scene_Genie Enhanced Context System Documentation

## Overview

The Scene_Genie plugin has been enhanced to provide LLM models with comprehensive scene and asset information, enabling better understanding of the environment and more contextual asset placement decisions.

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

## Future Enhancements

Potential areas for further improvement:
- Color palette extraction from textures
- Automatic asset relationship discovery
- Scene mood/atmosphere detection
- Advanced material analysis
- Real-time performance profiling 