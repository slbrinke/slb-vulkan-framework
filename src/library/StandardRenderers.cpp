#include "StandardRenderers.h"

ForwardRenderer::ForwardRenderer(std::shared_ptr<Context> &context, std::shared_ptr<Scene> &scene, ForwardRenderer::AntiAliasingMode antiAliasing, Renderer::MsaaMode msaaMode)
: Renderer(context, scene, msaaMode), m_antiAliasing(antiAliasing) {
    if(m_antiAliasing == AntiAliasingMode::morphological) {
        m_screenQuad = std::make_shared<Mesh>();
        m_screenQuad->addVertex(
            glm::vec3(-1.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec2(0.0f, 0.0f),
            glm::vec3(1.0f, 0.0f, 0.0f)
        );
        m_screenQuad->addVertex(
            glm::vec3(1.0f, -1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec2(1.0f, 0.0f),
            glm::vec3(1.0f, 0.0f, 0.0f)
        );
        m_screenQuad->addVertex(
            glm::vec3(1.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec2(1.0f, 1.0f),
            glm::vec3(1.0f, 0.0f, 0.0f)
        );
        m_screenQuad->addVertex(
            glm::vec3(-1.0f, 1.0f, 0.0f),
            glm::vec3(0.0f, 0.0f, 1.0f),
            glm::vec2(0.0f, 1.0f),
            glm::vec3(1.0f, 0.0f, 0.0f)
        );
        m_screenQuad->addIndex(0);
        m_screenQuad->addIndex(1);
        m_screenQuad->addIndex(2);
        m_screenQuad->addIndex(2);
        m_screenQuad->addIndex(3);
        m_screenQuad->addIndex(0);
        m_screenQuad->createBuffers(m_context);
    }

    setUpDescriptorSets();
    setUpRenderOutput();
    setUpRenderSteps();
    createCommandBuffers();
    createSyncObjects();
}

void ForwardRenderer::setUpDescriptorSets() {
    m_descriptorSets.resize(4, DescriptorSet(m_context, m_numSwapChainImages));
    m_descriptorSets[0].addBuffer("Camera", VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(CameraUniforms), false);
    m_descriptorSets[0].addBuffer("Renderer", VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(RendererUniforms), false);
    m_descriptorSets[0].addBuffer("Simulation", VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(SimulationUniforms), false);

    if(m_antiAliasing == AntiAliasingMode::morphological) {
        m_areaTexture = std::make_shared<Image>(m_context, "AreaMap32.png");
        m_descriptorSets[0].addCombinedImageSampler(m_areaTexture, VK_FILTER_NEAREST);
    }

    m_scene->init(m_context, m_descriptorSets);

    for(auto &descriptorSet : m_descriptorSets) {
        descriptorSet.init();
    }
}

void ForwardRenderer::setUpRenderOutput() {
    if(m_antiAliasing == AntiAliasingMode::multisampling) {
        // main shading result
        m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, true);
        auto bgColor = m_scene->getBackgroundColor();
        m_renderOutput.back().addSwapChainAttachment(m_swapChain, m_swapChainFormat, glm::vec4(bgColor, 1.0f));
        m_renderOutput.back().addDepthAttachment(m_depthFormat, 1.0f, false);

    } else if(m_antiAliasing == AntiAliasingMode::morphological) {
        // main shading result
        m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, false);
        auto bgColor = m_scene->getBackgroundColor();
        m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), true);
        m_renderOutput.back().addDepthAttachment(m_depthFormat, 1.0f, false);
        m_renderOutput.back().init(m_renderOutput.size() - 1);
        
        // edge texture
        m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, false);
        m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), true);
        m_renderOutput.back().addRenderPassInput(m_renderOutput[0].getAttachmentImage(0, 0, false), VK_FILTER_NEAREST);
        m_renderOutput.back().init(m_renderOutput.size() - 1);

        // blending weights
        m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, false);
        m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), true);
        m_renderOutput.back().addRenderPassInput(m_renderOutput[1].getAttachmentImage(0, 0, false), VK_FILTER_LINEAR);
        m_renderOutput.back().init(m_renderOutput.size() - 1);

        // anti-aliased result
        m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, false);
        m_renderOutput.back().addSwapChainAttachment(m_swapChain, m_swapChainFormat, glm::vec4(bgColor, 1.0f));
        m_renderOutput.back().addRenderPassInput(m_renderOutput[0].getAttachmentImage(0, 0, false), VK_FILTER_LINEAR);
        m_renderOutput.back().addRenderPassInput(m_renderOutput[2].getAttachmentImage(0, 0), VK_FILTER_NEAREST);
        m_renderOutput.back().init(m_renderOutput.size() - 1);
    }
}

void ForwardRenderer::setUpRenderSteps() {
    auto sceneCounts = m_scene->getSceneCounts();

    m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
    m_renderSteps.back().setName("Render Geometry to Screen");
    m_renderSteps.back().createShaderModules(
        {"forward/forwardPBShading.vert", "forward/forwardPBShading.frag"},
        m_descriptorSets, sceneCounts);
    m_renderSteps.back().setDepthTest(RenderStep::DepthTest::readAndWrite);
    m_renderSteps.back().initRenderStep(m_renderOutput[0], 0);
    auto geometryDrawCollector = std::make_shared<SceneMeshDrawCollector>(m_scene);
    geometryDrawCollector->setFilterFlags(SceneMeshDrawCollector::FilterFlagBits::renderOpaqueGeometry | SceneMeshDrawCollector::FilterFlagBits::renderEnvironmentMap);
    m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(geometryDrawCollector));

    if(m_antiAliasing == AntiAliasingMode::morphological) {
        auto screenQuadDrawCollector = std::make_shared<SingleMeshDrawCollector>(m_screenQuad);

        m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
        m_renderSteps.back().setName("Detect Edges");
        m_renderSteps.back().createShaderModules(
            {"anti-aliasing/mlaaDetectEdges.vert", "anti-aliasing/mlaaDetectEdges.frag"},
            m_descriptorSets, sceneCounts);
        m_renderSteps.back().initRenderStep(m_renderOutput[1], 0);
        m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(screenQuadDrawCollector));

        m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
        m_renderSteps.back().setName("Calculate Blend Weights");
        m_renderSteps.back().createShaderModules(
            {"anti-aliasing/mlaaCalculateBlendWeights.vert", "anti-aliasing/mlaaCalculateBlendWeights.frag"},
            m_descriptorSets, sceneCounts);
        m_renderSteps.back().initRenderStep(m_renderOutput[2], 0);
        m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(screenQuadDrawCollector));

        m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
        m_renderSteps.back().setName("Final Blending");
        m_renderSteps.back().createShaderModules(
            {"anti-aliasing/mlaaFinalBLending.vert", "anti-aliasing/mlaaFinalBlending.frag"},
            m_descriptorSets, sceneCounts);
        m_renderSteps.back().initRenderStep(m_renderOutput[3], 0);
        m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(screenQuadDrawCollector));
    }
}

void ForwardRenderer::cleanUp() {
    __super::cleanUp();
    m_screenQuad->cleanUp(m_context);
    if(m_areaTexture != nullptr) {
        m_areaTexture->cleanUp(m_context);
    }
}

DeferredRenderer::DeferredRenderer(std::shared_ptr<Context> &context, std::shared_ptr<Scene> &scene, Renderer::MsaaMode msaaMode)
: Renderer(context, scene, msaaMode) {
    setUpProxyGeometry();
    setUpDescriptorSets();
    setUpRenderOutput();
    setUpRenderSteps();
    createCommandBuffers();
    createSyncObjects();
}

void DeferredRenderer::setUpRenderOutput() {
    m_renderOutput.emplace_back(m_context, m_numSwapChainImages, VkExtent2D{m_shadowMapSize, m_shadowMapSize}, m_scene->getSceneCounts()[1], m_msaaSampleCount, false);
    m_renderOutput.back().addDepthAttachment(m_depthFormat, 1.0f, false, true);
    m_renderOutput.back().init(m_renderOutput.size() - 1);

    m_renderOutput.emplace_back(m_context, m_numSwapChainImages, m_imageExtent, 1, m_msaaSampleCount, true);
    //gbuffer
    m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), false);
    m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), false);
    m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), false);
    m_renderOutput.back().addDepthAttachment(m_depthFormat, 1.0f, false, false);
    //main shading
    m_renderOutput.back().addSubPass(true);
    m_renderOutput.back().addColorAttachment(VK_FORMAT_R16G16B16A16_UNORM, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f), false);
    // m_renderOutput.back().addRenderPassInput(m_renderOutput[0].getSubPassAttachment(0, 0), true);
    m_renderOutput.back().addRenderPassInput(m_renderOutput[0].getAttachmentImage(0, 0));
    m_renderOutput.back().addSubPassInput(0, 0);
    m_renderOutput.back().addSubPassInput(0, 1);
    m_renderOutput.back().addSubPassInput(0, 2);
    m_renderOutput.back().addSubPassInput(0, 3);
    //final composition/post processing
    m_renderOutput.back().addSubPass(true);
    m_renderOutput.back().addSwapChainAttachment(m_swapChain, m_swapChainFormat, glm::vec4(0.0f, 0.0f, 0.0f, 0.0f));
    m_renderOutput.back().addSubPassInput(1, 0);
    m_renderOutput.back().init(m_renderOutput.size() - 1);
}

void DeferredRenderer::setUpRenderSteps() {
    auto sceneCounts = m_scene->getSceneCounts();

    m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
    m_renderSteps.back().setName("Render Geometry to Shadow Maps");
    m_renderSteps.back().createShaderModules(
        {"shadow/renderMeshToShadowMap.vert", "shadow/renderMeshToShadowMap.geom"},
        m_descriptorSets, sceneCounts);
    m_renderSteps.back().setDepthTest(RenderStep::DepthTest::readAndWrite);
    m_renderSteps.back().initRenderStep(m_renderOutput[0], 0);
    auto shadowDrawCollector = std::make_shared<SceneMeshDrawCollector>(m_scene);
    shadowDrawCollector->setFilterFlags(SceneMeshDrawCollector::FilterFlagBits::renderOpaqueGeometry);
    shadowDrawCollector->setNumInstances(sceneCounts[1]);
    m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(shadowDrawCollector));

    m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
    m_renderSteps.back().setName("Render Geometry to GBuffer");
    m_renderSteps.back().createShaderModules(
        {"deferred/deferredMeshToGBuffer.vert", "deferred/deferredMeshToGBuffer.frag"},
        m_descriptorSets, sceneCounts);
    m_renderSteps.back().setDepthTest(RenderStep::DepthTest::readAndWrite);
    m_renderSteps.back().initRenderStep(m_renderOutput[1], 0);
    auto geometryDrawCollector = std::make_shared<SceneMeshDrawCollector>(m_scene);
    geometryDrawCollector->setFilterFlags(SceneMeshDrawCollector::FilterFlagBits::renderOpaqueGeometry);
    m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(geometryDrawCollector));

    m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
    m_renderSteps.back().setName("Render Light Proxy");
    m_renderSteps.back().createShaderModules(
        {"deferred/deferredLightProxy.vert", "deferred/deferredLightProxy.frag"},
        m_descriptorSets, sceneCounts);
    m_renderSteps.back().setCullMode(VK_CULL_MODE_FRONT_BIT);
    m_renderSteps.back().enableBlending();
    m_renderSteps.back().initRenderStep(m_renderOutput[1], 1);
    auto lightDrawCollector = std::make_shared<SceneLightProxyDrawCollector>(m_scene, m_lightProxies);
    m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(lightDrawCollector));

    m_renderSteps.emplace_back(m_context, m_numSwapChainImages);
    m_renderSteps.back().setName("Final Composition");
    m_renderSteps.back().createShaderModules(
        {"deferred/finalComposition.vert", "deferred/finalComposition.frag"},
        m_descriptorSets, sceneCounts);
    m_renderSteps.back().initRenderStep(m_renderOutput[1], 2);
    if(m_scene->hasEnvironmentMap()) {
        auto envMapDrawCollector = std::make_shared<SceneMeshDrawCollector>(m_scene);
        envMapDrawCollector->setFilterFlags(SceneMeshDrawCollector::FilterFlagBits::renderEnvironmentMap);
        m_renderSteps.back().setDrawCollector(std::static_pointer_cast<DrawCollector>(envMapDrawCollector));
    } else {

    }
}

void DeferredRenderer::setUpProxyGeometry() {
    m_lightProxies.resize(static_cast<size_t>(Light::Type::numTotal));

    // screen quad for directional light sources
    auto &quadProxy = m_lightProxies[static_cast<size_t>(Light::Type::directionalLight)];
    quadProxy = std::make_shared<Mesh>();
    quadProxy->addVertex(
        glm::vec3(-1.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec2(0.0f, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f)
    );
    quadProxy->addVertex(
        glm::vec3(1.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec2(0.0f, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f)
    );
    quadProxy->addVertex(
        glm::vec3(1.0f, 1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec2(0.0f, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f)
    );
    quadProxy->addVertex(
        glm::vec3(-1.0f, 1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f),
        glm::vec2(0.0f, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f)
    );
    quadProxy->addIndex(0);
    quadProxy->addIndex(1);
    quadProxy->addIndex(2);
    quadProxy->addIndex(2);
    quadProxy->addIndex(3);
    quadProxy->addIndex(0);
    
    // sphere for point light sources
    auto &sphereProxy = m_lightProxies[static_cast<size_t>(Light::Type::pointLight)];
    sphereProxy = std::make_shared<Mesh>();
    sphereProxy->addSphere(glm::vec3(0.0f), 1.0f, 30);
    
    // cone for spot light sources
    auto &coneProxy = m_lightProxies[static_cast<size_t>(Light::Type::spotLight)];
    coneProxy = std::make_shared<Mesh>();
    coneProxy->addCone(glm::vec3(0.0f, -1.0f, 0.0f), 1.0f, 1.0f, 30);
    
    for(auto &proxy : m_lightProxies) {
        proxy->createBuffers(m_context);
    }
}

void DeferredRenderer::cleanUp() {
    __super::cleanUp();
    
    for(auto &proxy : m_lightProxies) {
        proxy->cleanUp(m_context);
    }
}