#ifndef SLBVULKAN_DRAWCOLLECTOR_H
#define SLBVULKAN_DRAWCOLLECTOR_H

#include "Scene.h"

/**
 * Abstract drawcall manager superclass.
 * Handles all geometry drawcalls required in a RenderStep.
 */
class DrawCollector {
public:
    DrawCollector() = default;
    ~DrawCollector() = default;

    /**
     * Set up drawcall collection for the current frame and render step.
     * 
     * The current pipeline layout has to be provided to update push constants.
     * 
     * @param commandBuffer vulkan handle of the command buffer currently recording drawcalls
     * @param pipelineLayout vulkan handle of the pipeline layout used in the current render step
     */
    void update(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout);

    /**
     * Collect and record all required drawcalls for the current frame and render step.
     */
    virtual void draw() = 0;

protected:
    VkCommandBuffer m_commandBuffer = VK_NULL_HANDLE; /**< Vulkan handle of the command buffer used for the drawcalls */
    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE; /**< Vulkan handle of the pipeline layout used to update push constants */
};

/**
 * Draw Collector for instanced drawcalls of a specific Mesh.
 */
class SingleMeshDrawCollector : public DrawCollector {
public:
    /**
     * Set up draw collector with a given mesh.
     * 
     * @param mesh geometry that is drawn by this DrawCollector
     * @throw std::runtime_error if the vulkan buffers of the given mesh are not initialized
     */
    SingleMeshDrawCollector(std::shared_ptr<Mesh> &mesh);
    ~SingleMeshDrawCollector() = default;

    /**
     * Change the number of instances used in the drawcall
     * 
     * @param numInstances number of instances rendered of the mesh
     */
    void setNumInstances(std::uint32_t numInstances);

    void draw() override;

private:
    std::shared_ptr<Mesh> m_mesh; /**< Mesh that is drawn by this DrawCollector */
    std::uint32_t m_numInstances = 1; /**< Number of instances rendered of the mesh */
};

/**
 * Abstract draw collector managing all drawcalls for a given scene.
 * Traverses all SceneNodes to gather and record the drawcalls.
 */
class SceneDrawCollector : public DrawCollector {
public:
    /**
     * Set up draw collector with a given scene.
     * 
     * @param scene scene that is traversed for drawcalls
     */
    SceneDrawCollector(std::shared_ptr<Scene> &scene);
    ~SceneDrawCollector() = default;

    void draw() override;

    /**
     * Recursively traverse SceneNode during drawcall collection.
     * 
     * Aggregate node transformations by updating and passing on model matrix.
     * 
     * @param node current SceneNode checked for drawcalls
     * @param parentModel model matrix transforming the local coordinate system of the parent node into world coordinates
     */
    void drawNode(std::unique_ptr<SceneNode> &node, glm::mat4 parentModel = glm::mat4(1.0f));

    /**
     * Record drawcalls for a given node.
     * 
     * @param node current SceneNode checked for drawcalls
     * @param model model matrix transforming local coordinates of the node into world coordinates
     */
    virtual void doDrawNode(std::unique_ptr<SceneNode> &node, glm::mat4 model) = 0;

protected:
    std::shared_ptr<Scene> m_scene; /**< Scene that is traversed and checked for drawcalls */
};

/**
 * DrawCollector that handles drawcalls for all meshes in a scene.
 */
class SceneMeshDrawCollector : public SceneDrawCollector {
public:
    /**
     * Options to filter out drawcalls during SceneNode traversal.
     * Multiple options can be combined in the filter flags passed to setFilterFlags.
     */
    enum FilterFlagBits : std::uint32_t {
        renderOpaqueGeometry = 1, /**< Draw geometry with opacity == 1.0f */
        renderTransparentGeometry = 2, /**< Draw geometry with opacity < 1.0f */
        renderEnvironmentMap = 4 /**< Draw environment map (if the scene has one) */
    };

    SceneMeshDrawCollector(std::shared_ptr<Scene> &scene);
    ~SceneMeshDrawCollector() = default;

    /**
     * Change number of instances rendered of each mesh in the scene.
     * 
     * @param numInstances number of instances used for all drawcalls
     */
    void setNumInstances(std::uint32_t numInstances);

    /**
     * Change filter settings to omit certain drawcalls.
     * 
     * Filter flags are interpreted according to SceneNode::FilterFlagBits.
     * If a specific bit in the filter flags is set to 1 the associated drawcall is recorded.
     * If a bit is set to 0 the associated drawcall is omitted.
     * 
     * @param flags bit flag indicating all types of drawcalls that are recorded
     */
    void setFilterFlags(std::uint32_t flags);

    void draw() override;
    void doDrawNode(std::unique_ptr<SceneNode> &node, glm::mat4 model) override;

private:
    void drawEnvironmentMap(std::unique_ptr<SceneNode> &node);

    std::uint32_t m_numInstances = 1; /**< Number of instances rendered of each mesh */
    std::uint32_t m_filterFlags = FilterFlagBits::renderOpaqueGeometry | FilterFlagBits::renderTransparentGeometry | FilterFlagBits::renderEnvironmentMap;
};

/**
 * DrawCollector that handles the drawcalls for all light sources in a scene.
 * Draws the corresponding proxy geometry for each light source.
 */
class SceneLightProxyDrawCollector : public SceneDrawCollector {
public:
    /**
     * Set up draw collector with a given scene.
     * 
     * @param scene scene that is traversed for drawcalls
     * @param lightProxies list of proxy meshes for the different types of light sources
     */
    SceneLightProxyDrawCollector(std::shared_ptr<Scene> &scene, std::vector<std::shared_ptr<Mesh>> &lightProxies);
    ~SceneLightProxyDrawCollector() = default;

    void doDrawNode(std::unique_ptr<SceneNode> &node, glm::mat4 model) override;

private:
    std::vector<std::shared_ptr<Mesh>> m_lightProxies; /**< list of proxy meshes for directional, point, and spotlights */
};

#endif // SLBVULKAN_DRAWCOLLECTOR_H