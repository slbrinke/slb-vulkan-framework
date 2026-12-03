#ifndef SLBVULKAN_RENDEROUTPUT_H
#define SLBVULKAN_RENDEROUTPUT_H

#include "Context.h"
#include "Image.h"
#include "DescriptorSet.h"

/**
 * Render attachment for a specific output image.
 * 
 * Every attachment has a main image.
 * If multisampling is enabled in the subpass the main image is multisampled and an additional resolve image is created.
 * The attachment stores the index/indices of the image/s in the m_images list.
 */
struct Attachment {
    uint32_t mainIndex = 0; /**< Index of the main image in the RenderOuput m_images list */
    bool loadMain = false; /**< If true the main image is loaded from memory as the renderpass begins */
    bool storeMain = false; /**< If true the main image is written to memory after the renderpass ends */
    bool useMultisampling = false; /**< If true the main image is multisampled */
    bool hasResolve = false; /**< If true the attachment has an additional resolve image */
    uint32_t resolveIndex = 0; /**< Index of the multisampling resole image in the RenderOutput m_images list */
};

/**
 * Subset of outputs arranged in a separate vulkan subpass.
 */
struct SubPass {
    uint32_t numAttachments = 0; /**< Number of attachments associated with the subpass */
    uint32_t firstAttachment = 0; /**< Index of the first attachment associated with the subpass */

    std::vector<std::pair<uint32_t, uint32_t>> subPassInputs; /**< Indices of the attachments of previous subpasses used as input in this subpass */
    std::vector<std::pair<std::shared_ptr<Image>, VkFilter>> externalInputImages; /**< Images from external renderpasses used as input in this subpass */
    uint32_t descriptorSetIndex = 0; /**< Index of the descriptor set required if there are inputs for this subpass */

    uint32_t numColorAttachments = 0; /**< Number of color output attachments */
    bool useDepth = false; /**< True if the subpass has a depth attachment */
    bool useMultisampling = false; /**< True if MSAA is used when the subpass is active */

    bool reuseDepthAttachment = false; /**< True if the subpass reuses the depth attachment from a previous subpass */
    uint32_t reuseDepthAttachmentSource = 0; /**< Index of the subpass the reused depth attachment originates from */

    std::vector<VkClearAttachment> clearAttachments; /**< Clear values for all attachments in the subpass */
};

/**
 * Set of images a pipeline can render to.
 * 
 * Manages a vulkan renderpass and all attached images.
 */
class RenderOutput {
public:
    /**
     * Set up render output with an empty subpass.
     * 
     * A new smart pointer to the vulkan context is stored for later use.
     * 
     * @param context pointer to the vulkan context
     * @param numFramesInFlight number of images alternated in the swap chain
     * @param imageExtent size of all output images in number of pixels
     * @param numLayers number of layers of all output images
     * @param useMultisampling if true MSAA is used in the initial subpass
     */
    RenderOutput(std::shared_ptr<Context> &context, uint32_t numFramesInFlight, VkExtent2D imageExtent, uint32_t numLayers = 1, VkSampleCountFlagBits msaaSampleCount = VK_SAMPLE_COUNT_1_BIT, bool useMultisampling = false);
    ~RenderOutput();

    /**
     * Return the index assigned to the output by a renderer.
     * 
     * Render steps can use this index to indicate which output to render to.
     */
    uint32_t getIndex();

    /**
     * Return the number of color attachments of a specific subpass.
     * 
     * @param subPassIndex index of the subpass within the render output
     * @return number of color attachments of the subpass
     */
    uint32_t getNumSubPassColorAttachments(uint32_t subPassIndex);

    /**
     * Check whether a given subpass has a depth attachment.
     * 
     * Returns true if a depth attachment was added with addDepthAttachment or reuseDepthAttachment.
     * Should be called before setting the depth test in RenderStep.
     * 
     * @param subPassIndex index of the subpass within the render output
     * @return true if the subpass has a depth attachment
     */
    bool hasDepthAttachment(std::uint32_t subPassIndex);

    /**
     * Check whether a specific subpass contains multisampled images.
     * 
     * @param subPassIndex index of the subpass within the render output
     * @return true if the subpass attachments use multisampling
     */
    bool subPassUsesMultisampling(uint32_t subPassIndex);

    /**
     * Return the MSAA sample count of the multisampled attachments in this renderpass.
     * 
     * @return vulkan flags indicating the number of samples per pixel
     */
    VkSampleCountFlagBits getMsaaSampleCount();

    /**
     * Return the image used as attachment with a given index in a given subpass.
     * 
     * If the multisampled parameter is set to true, but the attachment is not multisampled
     * or if the multisampled parameter is false, but the main attachment image is multisampled without resolve,
     * an error is thrown.
     * 
     * @param subPassIndex index of the subpass within the render output
     * @param attachmentIndex index of the attachment within the subpass
     * @param multisampled if true returns the main multisampled image, otherwise returns the resolve image
     */
    std::shared_ptr<Image> &getAttachmentImage(std::uint32_t subPassIndex, std::uint32_t attachmentIndex, bool multisampled = false);

    /**
     * Check whether there are inputs defined for a specific subpass.
     * 
     * @param subPassIndex index of the subpass within the render output
     * @return true if the subpass has at least on subpass or external input
     */
    bool subPassHasInputs(uint32_t subPassIndex);

    /**
     * Return the descriptor set managing subpass and external inputs for a specific subpass.
     * 
     * @param subPassIndex index of the subpass within the render output
     */
    DescriptorSet &getInputDescriptorSet(uint32_t subPassIndex);

    /**
     * Return the vulkan renderpass encompassing all output images.
     * 
     * @return vulkan handle of the renderpass
     */
    VkRenderPass getRenderPass();

    /**
     * Add a new subset of output images.
     * 
     * @param useMultisampling if true MSAA is used when rendering to the output images
     */
    void addSubPass(bool useMultisampling);

    /**
     * Add a color attachment to the most recently added subpass.
     * 
     * @param colorFormat vulkan specification of the color format
     * @param clearColor clear values in rgba format
     * @param isExternalInput if true the resulting image can be used as input in a later render step
     */
    void addColorAttachment(VkFormat colorFormat, glm::vec4 clearColor = glm::vec4(0.0f), bool isExternalInput = false, bool isExternalMultisampledInput = false);

    /**
     * Add a depth attachment to the most recently added subpass.
     * 
     * @param depthFormat vulkan specification of the depth format
     * @param clearDepth clear value for the depth buffer
     * @param isExternalDepth if true the resulting image can be used as depth map in a later render output
     * @param isExternalInput if true the resulting image can be used as input in a later render step outside the render output
     */
    void addDepthAttachment(VkFormat depthFormat, float clearDepth = 1.0f, bool isExternalDepth = false, bool isExternalInput = false);

    /**
     * Specify a preexisting depth attachment to reuse in the most recently added subpass.
     * 
     * The depth attachment of a previous subpass is reused in the current subpass.
     * 
     * @param subPassIndex index of the subpass the depth attachment is taken from
     */
    void reuseDepthAttachment(uint32_t subPassIndex);

    /**
     * Set an external image to reuse in the most recently added subpass.
     * 
     * This can, for example, be an image used as depth attachment in an external renderpass.
     * The contents of the depth attachment are loaded from the image at the beginning of the renderpass.
     * 
     * @param attachmentImage image used as depth attachment in the subpass
     * @param clearDepth clear value for the depth buffer
     */
    void reuseDepthAttachment(std::shared_ptr<Image> &attachmentImage, float clearDepth = 1.0f);

    /**
     * Add a color attachment to write to the swap chain images.
     * 
     * @param swapChain vulkan handle of the swap chain
     * @param swapChainFormat vulkan specification of the color format used by the swap chain
     * @param clearColor clear values in rgba format
     */
    void addSwapChainAttachment(VkSwapchainKHR swapChain, VkFormat swapChainFormat, glm::vec4 clearColor = glm::vec4(0.0f));

    /**
     * Add an output image from an earlier subpass as input for the most recently added subpass.
     * 
     * @param srcSubPass index of the source subpass providing the input
     * @param srcAttachment index of the attachment in the source subpass
     */
    void addSubPassInput(uint32_t srcSubPass, uint32_t srcAttachment);

    /**
     * Add an external output image form an earlier renderpass as input for the most recently added subpass.
     * 
     * The image is added to the input descriptor set with descriptor type VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER.
     * 
     * @param attachmentImage image backing an attachment in an external renderpass
     * @param samplerFilter filter settings used to access the image in the shader
     */
    void addRenderPassInput(std::shared_ptr<Image> &attachmentImage, VkFilter samplerFilter = VK_FILTER_NEAREST);

    /**
     * Add custom sample positions used if MSAA is enabled.
     * 
     * If set up the custom sample locations are activated using vkCmdSetSampleLocationsEXT at the beginning of the renderpass.
     * Context::Extension::sampleLocations has to be enabled in order to use this.
     * 
     * @param sampleLocations vulkan-specific description of the sample locations in a pixel
     */
    void setCustomSampleLocations(std::vector<VkSampleLocationEXT> &sampleLocations);

    /**
     * Initialize subpasses, attachments and underlying images, and framebuffers.
     * 
     * Has to be called before using the render output.
     * Subpasses, attachments, and inputs cannot be changed after.
     * 
     * @param index 
     */
    void init(uint32_t index);

    /**
     * Activate the render output.
     * 
     * Commands recorded after this point render to this output.
     * The first subpass is active until switchSubPass is called.
     * 
     * @param commandBuffer graphics command buffer receiving the begin renderpass command
     * @param frameIndex index of the swap chain image to render to
     */
    void start(VkCommandBuffer commandBuffer, uint32_t frameIndex);

    /**
     * Switch the current subpass.
     * 
     * The dstSubPass has to succeed the current one in the m_subPasses list.
     * Once activated the output images of the new subpass are cleared.
     * 
     * @param commandBuffer graphics command buffer receiving the next subpass command(s)
     * @param dstSubPass index of the subpass to switch to
     */
    void switchSubPass(VkCommandBuffer commandBuffer, uint32_t dstSubPass);

    /**
     * Deactivate the render output.
     * 
     * Commands recorded after this point do not render to this output.
     * 
     * @param commandBuffer graphics command buffer receiving the end renderpass command
     */
    void end(VkCommandBuffer commandBuffer);

    /**
     * Destroy all vulkan components.
     * 
     * Renderpass, framebuffers, and images are destroyed in reverse order of creation.
     */
    void cleanUp();

private:
    /**
     * Initialize the actual output images.
     * 
     * The images themselves have already been created when the attachments were added.
     * Format, aspect, layout, etc. should also be set correctly at this point.
     * Here the actual VkImage, VkDeviceMemory, and VkImageView handles are created and allocated.
     */
    void createAttachments();

    /**
     * Create vulkan renderpass with all subpasses and attachments.
     * 
     * Attachment descriptions and references are derived from m_attachments.
     * Subpass descriptions and dependencies are gathered.
     * Subpass inputs are implemented via attachment references and subpass dependencies.
     */
    void createSubPasses();

    /**
     * Create vulkan renderpass with the VK_KHR_create_renderpass2 extension.
     * 
     * Attachment descriptions and references are derived from m_attachments.
     * Subpass descriptions and dependencies are gathered.
     * Subpass inputs are implemented via attachment references and subpass dependencies.
     */
    void createSubPasses2();

    /**
     * Create vulkan framebuffers with the image views of the output images.
     */
    void createFramebuffers();

    /**
     * Create and initialize descriptor sets for the subpasses with inputs.
     * 
     * For each subpass the inputs from other subpasses are added as descriptors with type VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT.
     * And external subpasses are added as descriptors with type VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER.
     */
    void createInputDescriptors();

    std::shared_ptr<Context> m_context; /**< Pointer to the vulkan context */
    uint32_t m_index = std::numeric_limits<uint32_t>::max(); /**< Unique index identifying the output set in the renderer */

    uint32_t m_numFramesInFlight; /**< Number of images necessary for swap chain attachment */
    VkExtent2D m_imageExtent; /**< Size of the output images in number of pixels */
    uint32_t m_numLayers; /**< Number of layers of each output image */
    VkSampleCountFlagBits m_msaaSampleCount; /**< Number of samples stored per pixel in the multisampled images */

    VkViewport m_viewport{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}; /**< Viewport definition to render to a section of the screen */
    VkRect2D m_scissor{0, 0, {0, 0}}; /**< Scissor region to restrict the rendering area */

    std::vector<VkSampleLocationEXT> m_customSampleLocations; /**< Sample positions used within a pixel if MSAA is enabled */

    VkRenderPass m_renderPass = VK_NULL_HANDLE; /**< Vulkan renderpass encompassing all subpasses and attachments */

    uint32_t m_numSubPasses = 0; /**< Number of subpasses in the vulkan renderpass */
    std::vector<SubPass> m_subPasses; /**< List of separate subpass output sets */

    uint32_t m_numAttachments = 0; /**< Total number of attachments */
    std::vector<Attachment> m_attachments; /**< List of output attachments */

    uint32_t m_numMultisampledImages = 0; /**< Total number of multisampled images */
    uint32_t m_numResolveImages = 0; /**< Total numbers of multisampling resolve images */
    std::vector<std::shared_ptr<Image>> m_images; /**< List of output images including multisampling resolve images */

    std::vector<VkFramebuffer> m_frameBuffers; /**< Framebuffers for frames in flight */

    std::vector<VkClearValue> m_clearValues; /**< Clear values for all attachments */

    uint32_t m_numSubPassInputs = 0; /**< Total number of inputs defined between subpasses in this output set */
    std::vector<DescriptorSet> m_inputDescriptorSets; /**< Descriptor sets communicating subpass and external inputs to shaders */

    uint32_t m_currentSubPass = 0; /**< Index of the active subpass */

};

#endif //SLBVULKAN_RENDEROUTPUT_H