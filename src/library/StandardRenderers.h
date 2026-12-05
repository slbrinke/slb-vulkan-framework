#ifndef SLBVULKAN_STANDARDRENDERERS_H
#define SLBVULKAN_STANDARDRENDERERS_H

#include "Renderer.h"

/**
 * Simple forward renderer using physically-based shading.
 * 
 * Iterates over all light sources in the main fragment shader to accumulate all lighting.
 */
class ForwardRenderer : public Renderer {
public:
    enum class AntiAliasingMode {
        multisampling,
        morphological
    };

    ForwardRenderer(std::shared_ptr<Context> &context, std::shared_ptr<Scene> &scene, AntiAliasingMode antiAliasing = AntiAliasingMode::multisampling, Renderer::MsaaMode msaaMode = Renderer::MsaaMode::eightSamples);
    ~ForwardRenderer() = default;

    void cleanUp() override;

private:
    void setUpDescriptorSets() override;
    void setUpRenderOutput() override;
    void setUpRenderSteps() override;

    AntiAliasingMode m_antiAliasing;
    std::shared_ptr<Image> m_areaTexture;

    std::shared_ptr<Mesh> m_screenQuad;
};

/**
 * Deferred renderer using physically-based shading.
 * 
 * Records geometry data in a gbuffer and then renders light proxy geometry in a second pass.
 */
class DeferredRenderer : public Renderer {
public:
    DeferredRenderer(std::shared_ptr<Context> &context, std::shared_ptr<Scene> &scene, Renderer::MsaaMode msaaMode = Renderer::MsaaMode::eightSamples);
    ~DeferredRenderer() = default;

    void cleanUp() override;

private:
    void setUpRenderOutput() override;
    void setUpRenderSteps() override;

    void setUpProxyGeometry();

    std::vector<std::shared_ptr<Mesh>> m_lightProxies; /**< Proxy geometry for the different types of light sources */
};

#endif //SLBVULKAN_STANDARDRENDERERS_H