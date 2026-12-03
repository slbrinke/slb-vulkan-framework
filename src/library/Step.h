#ifndef SLBVULKAN_STEP_H
#define SLBVULKAN_STEP_H

#include "Context.h"
#include "ResourceLoader.h"
#include "DescriptorSet.h"
#include "RenderOutput.h"
#include "Mesh.h"
#include "DrawCollector.h"

/**
 * Individual step within a rendering or compute process.
 * 
 * Encapsulates a vulkan pipeline with a set of shaders.
 * Manages the descriptor sets required by the shaders.
 * Can be added to a list of steps in a Renderer.
 * Stores what type of command is recorded by the Renderer.
 */
class Step {
public:
    Step(std::shared_ptr<Context> &context, uint32_t numFramesInFlight);
    ~Step();

    /**
     * Return the pipeline layout e.g. for push constant commands.
     * 
     * @return vulkan handle of the pipeline layout
     */
    VkPipelineLayout getPipelineLayout();

    /**
     * Return the name describing the purpose of this step in the pipeline.
     * 
     * @return name of the step
     */
    std::string getName();

    /**
     * Change the name displayed as debug label.
     * 
     * @param name new name describing the render or compute step
     */
    void setName(std::string name);

    /**
     * Load shader files and create shader modules.
     * 
     * The file names should end in ".vert", ".geom", ".frag", or ".comp" to denote different shader stages.
     * Shader contents are compiled into spir-v format and then loaded.
     * Required descriptor sets denoted with "#include ..." in the shader files are collected and added to m_descriptorSets.
     * 
     * @param shaderFiles names of shader files in the resources/shaders/file
     * @param descriptorSets list of all shader resource sets that the required subset is extracted from
     * @param sceneCounts numbers of different components in the scene
     */
    virtual void createShaderModules(const std::vector<std::string> &shaderFiles, std::vector<DescriptorSet> &descriptorSets, std::vector<uint32_t> &sceneCounts);

    /**
     * Activate render or compute step.
     * 
     * Commands recorded after this point use this pipeline.
     * 
     * @param commandBuffer command buffer receiving the bind pipeline command
     * @param frameIndex index of the current swap chain image
     */
    void start(VkCommandBuffer commandBuffer, uint32_t frameIndex);

    /**
     * Deactivate render or compute step.
     * 
     * Commands recorded after this point do not use this pipeline.
     * 
     * @param commandBuffer command buffer receiving the end debug label command
     */
    void end(VkCommandBuffer commandBuffer);

    /**
     * Destroy all vulkan components.
     * 
     * Vulkan pipeline, pipeline layout, and shader modules are destroyed in reverse order of creation.
     */
    void cleanUp();

protected:
    /**
     * Return the shader stage matching the suffix of a file name.
     * 
     * @param fileName name of a shader file
     * @return vulkan shader stage flag
     */
    VkShaderStageFlagBits getShaderStage(const std::string &fileName);

    std::shared_ptr<Context> m_context; /**< Pointer to the vulkan context */
    uint32_t m_numFramesInFlight; /**< Number of images alternated in the swap chain */

    std::string m_name = "Unnamed Render/Compute Step"; /**< Name describing the render/compute step */
    VkPipelineBindPoint m_bindPoint; /**< Pipeline bind point distinguishing compute from graphics */

    std::vector<VkShaderModule> m_shaderModules; /**< Vulkan handles of the shader modules */
    std::vector<VkShaderStageFlagBits> m_shaderStages; /**< Vulkan shader stage flags for each shader module */

    std::vector<uint32_t> m_requiredDescriptorSets; /**< Absolute indices of the required descriptor sets */
    std::vector<VkDescriptorSetLayout> m_descriptorSetLayouts; /**< Layouts of the required descriptor sets */
    std::vector<std::vector<VkDescriptorSet>> m_descriptorSets; /**< Required descriptor sets for each frame in flight */

    VkPipelineLayout m_pipelineLayout = VK_NULL_HANDLE; /**< Vulkan pipeline layout encompassing descriptor sets and push constants */
    VkPipeline m_pipeline = VK_NULL_HANDLE; /**< Vulkan pipeline containing all relevant settings and components of the render step */
};

/**
 * Individual step within a rendering process.
 * 
 * Has to be connected to a specific RenderOutput to function.
 * Manages render settings like primitive assembly, culling, and blending.
 */
class RenderStep : public Step {
public:
    /**
     * Type of depth test used in a RenderStep.
     */
    enum class DepthTest {
        none, /**< No fragments are discarded */
        readOnly, /**< Fragments are discarded, but new depth is not written to the depth attachment */
        readAndWrite /**< Fragments are discarded and new depth values are written to the attachment */
    };

    RenderStep(std::shared_ptr<Context> &context, uint32_t numFramesInFlight);
    ~RenderStep() = default;

    /**
     * Return the DrawCollector used to record the necessary drawcalls in this RenderStep.
     * 
     * @return pointer to the drawcall collector
     */
    std::shared_ptr<DrawCollector> &getDrawCollector();

    /**
     * Return the index of the render output this step renders to.
     */
    uint32_t getOutputIndex();

    /**
     * Return the index of the subset of images within the render output.
     */
    uint32_t getSubPassIndex();

    /**
     * Change the type of primitives rendered by this render step.
     * 
     * Typical values include VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, etc.
     * 
     * @param topology primitive type assembled from vertex data
     */
    void setPrimitiveTopology(VkPrimitiveTopology topology);

    /**
     * Change the type of depth test used during this render step.
     * 
     * The different modes distinguish enabled depth test for both read and write.
     * 
     * @param depthTest depth test mode
     */
    void setDepthTest(DepthTest depthTest);

    /**
     * Change the culling settings for rendering.
     * 
     * Per default culling is set to VK_CULL_MODE_NONE.
     * If it is set to VK_CULL_MODE_BACK_BIT only front faces are rendered.
     * If it is set to VK_CULL_MODE_FRONT_BIT only back faces are rendered.
     * 
     * @param mode vulkan specification of the new cull mode
     */
    void setCullMode(VkCullModeFlags mode);

    /**
     * Activate blending during this render step.
     * 
     * Blend factors are all set to one.
     */
    void enableBlending();

    /**
     * Set up vulkan pipeline with the specified shaders and render settings.
     * 
     * Shaders have to be loaded before this point and cannot be changed after.
     * 
     * @param output set of output images this step renders to
     * @param subPassIndex index of the subpass the step renders to
     */
    void initRenderStep(RenderOutput &output, uint32_t subPassIndex);

    /**
     * Change the DrawCollector used to record the necessary drawcalls in this RenderStep.
     * 
     * @param drawCollector pointer to the draw collector
     */
    void setDrawCollector(std::shared_ptr<DrawCollector> &drawCollector);

private:

    VkPrimitiveTopology m_primitiveTopology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; /**< Topology dictating how primitives are assembled for the rendered geometry */
    VkCullModeFlags m_cullMode = VK_CULL_MODE_NONE; /**< Culling settings */
    bool m_useDepth = true; /**< If true depth testing is enabled in the vulkan pipeline */
    DepthTest m_depthTest = DepthTest::none; /**< Type of depth test used in the vulkan pipeline */
    bool m_useBlending = false; /**< If true blending is enabled in the vulkan pipeline */

    uint32_t m_outputIndex = 0; /**< Index of the output this step renders to within the renderer */
    uint32_t m_subPassIndex = 0; /**< Index of the subpass within the render output */

    std::shared_ptr<DrawCollector> m_drawCollector = nullptr; /**< DrawCollector used to record all necessary drawcalls in this RenderStep */
};

/**
 * Compute mode dictating the type of dispatch executed in a compute step.
 */
enum ComputeMode {
    computeSimple, /**< Simple compute command with a fixed size */
    computeIterated, /**< Multiple compute commands with the same fixed size */
    computeCascaded /**< Sequence of compute commands with varying work group size */
};

class ComputeStep : public Step {
public:
    ComputeStep(std::shared_ptr<Context> &context, uint32_t numFramesInFlight);
    ~ComputeStep() = default;

    /**
     * Return the compute mode.
     * 
     * @return type of compute command
     */
    ComputeMode getComputeMode();

    /**
     * Return the size of the compute dispatch.
     * 
     * @return number of invocations of the compute command
     */
    uint32_t getComputeSize();

    /**
     * Return the number of compute iterations.
     * 
     * This is only relevant if the compute mode is computeIterated.
     * Otherwise the value should be set to 1.
     * 
     * @return number of compute dispatch calls executed in this step
     */
    uint32_t getNumIterations();

    /**
     * Change the type of command executed by this compute step.
     * 
     * @param mode type of compute command
     * @param size number of invocations
     */
    void setComputeMode(ComputeMode mode, uint32_t size);

    /**
     * Change the number of compute iterations.
     * 
     * This is only relevant if the compute mode is computeIterated.
     * Otherwise the value should be set to 1.
     * 
     * @param numIterations number of compute dispatch calls executed in this step
     */
    void setNumIterations(uint32_t numIterations);

    void createShaderModules(const std::vector<std::string> &shaderFiles, std::vector<DescriptorSet> &descriptorSets, std::vector<uint32_t> &sceneCounts) override;

    /**
     * Set up vulkan pipeline with the specified compute shader.
     */
    void initComputeStep();

private:

    ComputeMode m_computeMode = computeSimple; /**< Type of compute dispatch executed as the main command */
    uint32_t m_computeSize = 100; /**< Number of invocations of the compute shader */
    uint32_t m_numIterations = 1; /**< Number of compute dispatch calls */
    
};

#endif //SLBVULKAN_STEP_H