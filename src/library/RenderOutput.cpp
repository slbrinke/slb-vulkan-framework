#include "RenderOutput.h"

RenderOutput::RenderOutput(std::shared_ptr<Context> &context, uint32_t numFramesInFlight, VkExtent2D imageExtent, uint32_t numLayers, VkSampleCountFlagBits msaaSampleCount, bool useMultisampling)
: m_context(context), m_numFramesInFlight(numFramesInFlight), m_imageExtent(imageExtent), m_numLayers(numLayers), m_msaaSampleCount(msaaSampleCount) {
    //there has to be at least one subpass
    addSubPass(useMultisampling);

    m_viewport.width = static_cast<float>(m_imageExtent.width);
    m_viewport.height = static_cast<float>(m_imageExtent.height);
    m_scissor.extent = m_imageExtent;
}

RenderOutput::~RenderOutput() {
    m_context = nullptr;
}

uint32_t RenderOutput::getIndex() {
    return m_index;
}

uint32_t RenderOutput::getNumSubPassColorAttachments(uint32_t subPassIndex) {
    if(subPassIndex < m_numSubPasses) {
        return m_subPasses[subPassIndex].numColorAttachments;
    }

    throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
}

bool RenderOutput::hasDepthAttachment(std::uint32_t subPassIndex) {
    if(subPassIndex < m_numSubPasses) {
        return m_subPasses[subPassIndex].useDepth || m_subPasses[subPassIndex].reuseDepthAttachment;
    }

    throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
}

bool RenderOutput::subPassUsesMultisampling(uint32_t subPassIndex) {
    if(subPassIndex < m_numSubPasses) {
        return m_subPasses[subPassIndex].useMultisampling;
    }

    throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
}

VkSampleCountFlagBits RenderOutput::getMsaaSampleCount() {
    return m_msaaSampleCount;
}

std::shared_ptr<Image> &RenderOutput::getAttachmentImage(std::uint32_t subPassIndex, std::uint32_t attachmentIndex, bool multisampled) {
    if(subPassIndex >= m_numSubPasses || attachmentIndex >= m_subPasses[subPassIndex].numAttachments) {
        throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass " + std::to_string(subPassIndex) + " with attachment " + std::to_string(attachmentIndex));
    }
    
    auto &attachment = m_attachments[m_subPasses[subPassIndex].firstAttachment + attachmentIndex];

    if(attachment.useMultisampling) {
        if(multisampled) {
            return m_images[attachment.mainIndex];
        } else {
            if(!attachment.hasResolve) {
                throw std::runtime_error("RENDER OUTPUT ERROR: Attachment " + std::to_string(attachmentIndex) + " in subpass " + std::to_string(subPassIndex) + " has no resolve image.");
            }
            return m_images[attachment.resolveIndex];
        }
    }

    if(multisampled) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Attachment " + std::to_string(attachmentIndex) + " in subpass " + std::to_string(subPassIndex) + " is not multisampled.");
    }

    return m_images[attachment.mainIndex];
}

bool RenderOutput::subPassHasInputs(uint32_t subPassIndex) {
    if(subPassIndex < m_numSubPasses) {
        return !m_subPasses[subPassIndex].subPassInputs.empty() || !m_subPasses[subPassIndex].externalInputImages.empty();
    }

    throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
}

DescriptorSet &RenderOutput::getInputDescriptorSet(uint32_t subPassIndex) {
    if(subPassIndex < m_numSubPasses) {
        return m_inputDescriptorSets[m_subPasses[subPassIndex].descriptorSetIndex];
    }

    throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
}

VkRenderPass RenderOutput::getRenderPass() {
    return m_renderPass;
}

void RenderOutput::addSubPass(bool useMultisampling) {
    m_subPasses.resize(m_numSubPasses + 1);
    auto &subPass = m_subPasses[m_numSubPasses];
    m_numSubPasses++;

    subPass.firstAttachment = m_numAttachments;
    subPass.useMultisampling = useMultisampling && m_msaaSampleCount != VK_SAMPLE_COUNT_1_BIT;
}

void RenderOutput::addColorAttachment(VkFormat colorFormat, glm::vec4 clearColor, bool isExternalInput, bool isExternalMultisampledInput) {
    m_attachments.resize(m_numAttachments + 1);
    auto &attachment = m_attachments[m_numAttachments];
    auto &subPass = m_subPasses[m_numSubPasses - 1];

    //properties of the new attachment image
    attachment.mainIndex = m_images.size();
    attachment.loadMain = false;
    attachment.storeMain = true;
    m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT));
    m_images[attachment.mainIndex]->setNumLayers(m_numLayers);
    m_images[attachment.mainIndex]->setFormat(colorFormat);
    m_images[attachment.mainIndex]->setAspect(VK_IMAGE_ASPECT_COLOR_BIT);
    m_images[attachment.mainIndex]->setLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    m_clearValues.resize(m_clearValues.size() + 1);
    m_clearValues.back().color = {clearColor.x, clearColor.y, clearColor.z, clearColor.w};

    if(subPass.useMultisampling) {
        attachment.useMultisampling = true;
        m_images[attachment.mainIndex]->setSampleCount(m_msaaSampleCount);

        if(isExternalMultisampledInput) {
            attachment.storeMain = true;
            m_images[attachment.mainIndex]->addUsage(VK_IMAGE_USAGE_SAMPLED_BIT);
            m_images[attachment.mainIndex]->setInitialLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            
        } else {
            attachment.storeMain = false;
            m_images[attachment.mainIndex]->addUsage(VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT);
        }

        //if multisampling is used add an image to resolve to
        if(isExternalInput) {
            attachment.hasResolve = true;
            attachment.resolveIndex = m_images.size();
            m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT));
            m_images[attachment.resolveIndex]->setNumLayers(m_numLayers);
            m_images[attachment.resolveIndex]->setFormat(colorFormat);
            m_images[attachment.resolveIndex]->setAspect(VK_IMAGE_ASPECT_COLOR_BIT);
            m_images[attachment.resolveIndex]->setLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            m_images[attachment.resolveIndex]->addUsage(VK_IMAGE_USAGE_SAMPLED_BIT);
            m_images[attachment.resolveIndex]->setInitialLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_images[attachment.resolveIndex]->setFinalLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_numResolveImages++;

            m_clearValues.resize(m_clearValues.size() + 1);
            m_clearValues.back().color = {clearColor.x, clearColor.y, clearColor.z, clearColor.w};
        }
        m_numMultisampledImages++;

    } else if(isExternalInput) {
        m_images[attachment.mainIndex]->addUsage(VK_IMAGE_USAGE_SAMPLED_BIT);
        m_images[attachment.mainIndex]->setInitialLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    m_numAttachments++;
    subPass.numAttachments++;
    subPass.numColorAttachments++;
}

void RenderOutput::addDepthAttachment(VkFormat depthFormat, float clearDepth, bool isExternalDepth, bool isExternalInput) {
    m_attachments.resize(m_numAttachments + 1);
    auto &attachment = m_attachments[m_numAttachments];
    auto &subPass = m_subPasses[m_numSubPasses - 1];

    //properties of the new attachment image
    attachment.mainIndex = m_images.size();
    attachment.loadMain = false;
    attachment.storeMain = true;
    m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT));
    m_images[attachment.mainIndex]->setNumLayers(m_numLayers);
    m_images[attachment.mainIndex]->setFormat(depthFormat);
    m_images[attachment.mainIndex]->setAspect(VK_IMAGE_ASPECT_DEPTH_BIT);
    m_images[attachment.mainIndex]->setLayout(VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

    m_clearValues.resize(m_clearValues.size() + 1);
    m_clearValues.back().depthStencil = {clearDepth, 0};

    if(subPass.useMultisampling) {
        attachment.useMultisampling = true;
        attachment.storeMain = false;
        m_images[attachment.mainIndex]->setSampleCount(m_msaaSampleCount);
        m_numMultisampledImages++;
    }

    if(isExternalDepth) {
        attachment.storeMain = true;
        m_images[attachment.mainIndex]->setInitialLayout(VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
    }

    //certain settings have to be changed if the image is used as input outside of the renderpass
    if(isExternalInput) {
        if(subPass.useMultisampling) {
            attachment.hasResolve = true;
            attachment.resolveIndex = m_images.size();
            m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT));
            m_images[attachment.resolveIndex]->setNumLayers(m_numLayers);
            m_images[attachment.resolveIndex]->setFormat(depthFormat);
            m_images[attachment.resolveIndex]->setAspect(VK_IMAGE_ASPECT_DEPTH_BIT);
            m_images[attachment.resolveIndex]->setInitialLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_images[attachment.resolveIndex]->setFinalLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_numResolveImages++;
        } else {
            m_images[attachment.mainIndex]->addUsage(VK_IMAGE_USAGE_SAMPLED_BIT);

            m_images[attachment.mainIndex]->setInitialLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
    }

    m_numAttachments++;
    subPass.numAttachments++;
    subPass.useDepth = true;
}

void RenderOutput::reuseDepthAttachment(uint32_t subPassIndex) {
    if(subPassIndex >= m_numSubPasses) {
        throw std::runtime_error("RENDER OUTPUT ERROR: There is no subpass with index " + subPassIndex);
    }
    if(!m_subPasses[subPassIndex].useDepth) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Cannot reuse depth attachment from subpass " + subPassIndex);
    }
    
    auto &subPass = m_subPasses[m_numSubPasses - 1];

    subPass.reuseDepthAttachment = true;
    subPass.reuseDepthAttachmentSource = subPassIndex;
}

void RenderOutput::reuseDepthAttachment(std::shared_ptr<Image> &attachmentImage, float clearDepth) {
    m_attachments.resize(m_numAttachments + 1);
    auto &attachment = m_attachments[m_numAttachments];
    auto &subPass = m_subPasses[m_numSubPasses - 1];

    if(attachmentImage->getWidth() != m_imageExtent.width
    || attachmentImage->getHeight() != m_imageExtent.height
    || attachmentImage->getNumLayers() != m_numLayers) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Depth attachment size does not fit this render pass.");
    }

    auto checkSampleCount = subPass.useMultisampling ? m_msaaSampleCount : VK_SAMPLE_COUNT_1_BIT;
    if(attachmentImage->getSampleCount() != checkSampleCount) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Depth attachment sample count does not fit this subpass.");
    }

    //properties of the new attachment image
    attachment.mainIndex = m_images.size();
    attachment.loadMain = true;
    attachment.storeMain = false;
    m_images.push_back(attachmentImage);

    m_clearValues.resize(m_clearValues.size() + 1);
    m_clearValues.back().depthStencil = {clearDepth, 0};

    if(subPass.useMultisampling) {
        m_numMultisampledImages++;
    }

    m_numAttachments++;
    subPass.numAttachments++;
    subPass.useDepth = true;
}

void RenderOutput::addSwapChainAttachment(VkSwapchainKHR swapChain, VkFormat swapChainFormat, glm::vec4 clearColor) {
    m_attachments.resize(m_numAttachments + 1);
    auto &attachment = m_attachments[m_numAttachments];
    auto &subPass = m_subPasses[m_numSubPasses - 1];

    //properties of the new attachment image
    attachment.mainIndex = m_images.size();
    attachment.loadMain = false;
    attachment.storeMain = true;
    m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT));
    m_images[attachment.mainIndex]->setFormat(swapChainFormat);
    m_images[attachment.mainIndex]->setAspect(VK_IMAGE_ASPECT_COLOR_BIT);
    m_images[attachment.mainIndex]->setLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    m_clearValues.resize(m_clearValues.size() + 1);
    m_clearValues.back().color = {clearColor.x, clearColor.y, clearColor.z, clearColor.w};

    //if multisampling is used resolve to swap chain images
    if(subPass.useMultisampling) {
        attachment.useMultisampling = true;
        attachment.storeMain = false;
        m_images[attachment.mainIndex]->setSampleCount(m_msaaSampleCount);
        
        attachment.hasResolve = true;
        attachment.resolveIndex = m_images.size();
        m_images.push_back(std::make_shared<Image>(m_imageExtent.width, m_imageExtent.height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT));
        m_images[attachment.resolveIndex]->setFormat(swapChainFormat);
        m_images[attachment.resolveIndex]->setAspect(VK_IMAGE_ASPECT_COLOR_BIT);
        m_images[attachment.resolveIndex]->useSwapChain(m_context, swapChain);
        m_images[attachment.resolveIndex]->setLayout(VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        m_images[attachment.resolveIndex]->setFinalLayout(VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        m_numResolveImages++;

        m_clearValues.resize(m_clearValues.size() + 1);
        m_clearValues.back().color = {clearColor.x, clearColor.y, clearColor.z, clearColor.w};

        m_numMultisampledImages++;
    } else {
        m_images[attachment.mainIndex]->useSwapChain(m_context, swapChain);

        m_images[attachment.mainIndex]->setFinalLayout(VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    }

    m_numAttachments++;
    subPass.numAttachments++;
    subPass.numColorAttachments++;
}

void RenderOutput::addSubPassInput(uint32_t srcSubPass, uint32_t srcAttachment) {
    //VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT has to be added in the image usage flags
    m_images[m_attachments[m_subPasses[srcSubPass].firstAttachment + srcAttachment].mainIndex]->addUsage(VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT);
    
    //the indices are only stored for now
    //the required attachment references and subpass dependencies are handled in createSubPasses
    m_subPasses[m_numSubPasses - 1].subPassInputs.emplace_back(srcSubPass, srcAttachment);
    m_numSubPassInputs++;
}

void RenderOutput::addRenderPassInput(std::shared_ptr<Image> &attachmentImage, VkFilter samplerFilter) {
    m_subPasses[m_numSubPasses - 1].externalInputImages.emplace_back(attachmentImage, samplerFilter);
}

void RenderOutput::setCustomSampleLocations(std::vector<VkSampleLocationEXT> &sampleLocations) {
    m_customSampleLocations = sampleLocations;
}

void RenderOutput::init(uint32_t index) {
    m_index = index;
    
    createAttachments();
    if(m_context->deviceExtensionEnabled(Context::Extension::createRenderPass2)) {
        createSubPasses2();
    } else {
        createSubPasses();
    }
    createFramebuffers();
    createInputDescriptors();

    std::cout << "   RENDER OUTPUT: Created output " << m_index << " with " << m_numSubPasses << " subpasses and " << m_numAttachments << " attachments." << std::endl;
}

void RenderOutput::createAttachments() {
    for(auto &image : m_images) {
        //check if the images are already created and allocated (e.g. already retrieved from the swap chain)
        if(!image->hasHandle()) {
            image->createAndAllocate(m_context);
        }
        if(!image->hasViews()) {
            image->createViews(m_context);
        }

        //transition to initial layout if necessary
        if(image->getInitialLayout() != VK_IMAGE_LAYOUT_UNDEFINED) {
            image->transitionLayout(m_context, VK_IMAGE_LAYOUT_UNDEFINED, image->getInitialLayout());
        }
    }
}

void RenderOutput::createSubPasses() {
    std::vector<VkSubpassDescription> spDescriptions(m_numSubPasses);
    std::vector<VkSubpassDependency> spDependencies(0);
    // spDependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    // spDependencies[0].dstSubpass = 0;
    // spDependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    // spDependencies[0].srcAccessMask = 0;
    // spDependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    // spDependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    // spDependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    std::vector<VkAttachmentDescription> aDescriptions(m_numAttachments + m_numResolveImages);
    std::vector<VkAttachmentReference> aReferences(m_numAttachments + m_numMultisampledImages);
    std::vector<VkAttachmentReference> iaReferences(m_numSubPassInputs);

    for(auto & attachment : m_attachments) {
        aDescriptions[attachment.mainIndex].format = m_images[attachment.mainIndex]->getFormat();
        aDescriptions[attachment.mainIndex].samples = m_images[attachment.mainIndex]->getSampleCount();
        aDescriptions[attachment.mainIndex].loadOp = attachment.loadMain ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
        aDescriptions[attachment.mainIndex].storeOp = attachment.storeMain ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].initialLayout = m_images[attachment.mainIndex]->getInitialLayout();
        aDescriptions[attachment.mainIndex].finalLayout = m_images[attachment.mainIndex]->getFinalLayout();
        if(attachment.hasResolve) {
            aDescriptions[attachment.resolveIndex].format = m_images[attachment.resolveIndex]->getFormat();
            aDescriptions[attachment.resolveIndex].samples = VK_SAMPLE_COUNT_1_BIT;
            aDescriptions[attachment.resolveIndex].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            aDescriptions[attachment.resolveIndex].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].initialLayout = m_images[attachment.resolveIndex]->getInitialLayout();
            aDescriptions[attachment.resolveIndex].finalLayout = m_images[attachment.resolveIndex]->getFinalLayout();
        }
    }

    uint32_t aOffset = 0;
    uint32_t iaOffset = 0;
    uint32_t depOffset = spDependencies.size();
    for(uint32_t sp=0; sp<m_numSubPasses; sp++) {
        auto &subPass = m_subPasses[sp];

        //subpass dependency for multisampling
        // if(m_subPasses[sp].useMultisampling) {
        //     spDependencies.resize(depOffset + 1);
        //     spDependencies[depOffset].srcSubpass = VK_SUBPASS_EXTERNAL;
        //     spDependencies[depOffset].dstSubpass = sp;
        //     spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        //     spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        //     spDependencies[depOffset].srcAccessMask = 0;
        //     spDependencies[depOffset].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
        //     spDependencies[depOffset].dependencyFlags = 0;
        //     depOffset++;
        // }

        //subpass dependency for reused depth attachment
        if(m_subPasses[sp].reuseDepthAttachment) {
            spDependencies.resize(depOffset + 1);
            spDependencies[depOffset].srcSubpass = m_subPasses[sp].reuseDepthAttachmentSource;
            spDependencies[depOffset].dstSubpass = sp;
            spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            spDependencies[depOffset].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            spDependencies[depOffset].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
            spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
            depOffset++;
        }

        //subpass inputs
        uint32_t numInputs = subPass.subPassInputs.size();
        std::set<uint32_t> depSrcSubPasses;
        for(uint32_t i=0; i<numInputs; i++) {
            auto &input = subPass.subPassInputs[i];
            auto &source = m_attachments[m_subPasses[input.first].firstAttachment + input.second];
            iaReferences[iaOffset + i].attachment = source.mainIndex;
            iaReferences[iaOffset + i].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            if(depSrcSubPasses.find(input.first) == depSrcSubPasses.end()) {
                spDependencies.resize(depOffset + 1);
                spDependencies[depOffset].srcSubpass = input.first;
                spDependencies[depOffset].dstSubpass = sp;
                spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
                spDependencies[depOffset].dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT;
                spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
                if(input.second < m_subPasses[input.first].numColorAttachments) {
                    spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                    spDependencies[depOffset].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                } else {
                    spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
                    spDependencies[depOffset].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                }
                depOffset++;
                depSrcSubPasses.emplace(input.first);
            }
            
        }
        if(numInputs > 0)
        {
            spDescriptions[sp].inputAttachmentCount = numInputs;
            spDescriptions[sp].pInputAttachments = &iaReferences[iaOffset];
            iaOffset += numInputs;
        }

        //external renderpass inputs
        bool colorInput = false;
        bool depthInput = false;
        for(auto &externalInputImage : subPass.externalInputImages) {
            if(externalInputImage.first->getAspectMask() == VK_IMAGE_ASPECT_COLOR_BIT) {
                colorInput = true;
            } else if(externalInputImage.first->getAspectMask() == VK_IMAGE_ASPECT_DEPTH_BIT) {
                depthInput = true;
            }
        }
        if(colorInput || depthInput) {
            spDependencies.resize(depOffset + 1);
            spDependencies[depOffset].srcSubpass = VK_SUBPASS_EXTERNAL;
            spDependencies[depOffset].dstSubpass = sp;
            if(colorInput) {
                spDependencies[depOffset].srcStageMask |= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                spDependencies[depOffset].srcAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            }
            if(depthInput) {
                spDependencies[depOffset].srcStageMask |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
                spDependencies[depOffset].srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            }
            spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            spDependencies[depOffset].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
            depOffset++;
        }

        //attachment definitions
        uint32_t maOffset = 0;
        for(uint32_t a=0; a<subPass.numAttachments; a++) {
            auto &attachment = m_attachments[subPass.firstAttachment + a];

            aReferences[aOffset + a].attachment = attachment.mainIndex;
            aReferences[aOffset + a].layout = m_images[attachment.mainIndex]->getLayout();
            if(attachment.useMultisampling) {
                if(attachment.hasResolve) {
                    aReferences[aOffset + subPass.numAttachments + maOffset].attachment = attachment.resolveIndex;
                    aReferences[aOffset + subPass.numAttachments + maOffset].layout = m_images[attachment.resolveIndex]->getLayout(); //VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                } else {
                    aReferences[aOffset + subPass.numAttachments + maOffset].attachment = VK_ATTACHMENT_UNUSED;
                }
                maOffset++;
            }

        }
        spDescriptions[sp].colorAttachmentCount = subPass.numColorAttachments;
        spDescriptions[sp].pColorAttachments = &aReferences[aOffset];
        if(subPass.useDepth) {
            spDescriptions[sp].pDepthStencilAttachment = &aReferences[aOffset + subPass.numColorAttachments];
        }
        if(subPass.reuseDepthAttachment) {
            spDescriptions[sp].pDepthStencilAttachment = spDescriptions[subPass.reuseDepthAttachmentSource].pDepthStencilAttachment;
        }
        if(maOffset > 0) {
            spDescriptions[sp].pResolveAttachments = &aReferences[aOffset + subPass.numAttachments];
        }
        aOffset += subPass.numAttachments + maOffset;

    }

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(aDescriptions.size());
    renderPassInfo.pAttachments = aDescriptions.data();
    renderPassInfo.subpassCount = m_numSubPasses;
    renderPassInfo.pSubpasses = spDescriptions.data();
    renderPassInfo.dependencyCount = static_cast<uint32_t>(spDependencies.size());
    renderPassInfo.pDependencies = spDependencies.data();

    if(vkCreateRenderPass(m_context->getDevice(), &renderPassInfo, nullptr, &m_renderPass) != VK_SUCCESS) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Could not create render pass.");
    }
}

void RenderOutput::createSubPasses2() {
    std::vector<VkSubpassDescription2> spDescriptions(m_numSubPasses);
    std::vector<VkSubpassDependency2> spDependencies;

    std::vector<VkAttachmentDescription2> aDescriptions(m_numAttachments + m_numResolveImages);
    std::vector<VkAttachmentReference2> aReferences(m_numAttachments + m_numMultisampledImages);
    std::vector<VkAttachmentReference2> iaReferences(m_numSubPassInputs);

    for(auto & attachment : m_attachments) {
        aDescriptions[attachment.mainIndex].sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2;
        aDescriptions[attachment.mainIndex].format = m_images[attachment.mainIndex]->getFormat();
        aDescriptions[attachment.mainIndex].samples = m_images[attachment.mainIndex]->getSampleCount();
        aDescriptions[attachment.mainIndex].loadOp = attachment.loadMain ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
        aDescriptions[attachment.mainIndex].storeOp = attachment.storeMain ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        aDescriptions[attachment.mainIndex].initialLayout = m_images[attachment.mainIndex]->getInitialLayout();
        aDescriptions[attachment.mainIndex].finalLayout = m_images[attachment.mainIndex]->getFinalLayout();
        if(attachment.hasResolve) {
            aDescriptions[attachment.resolveIndex].sType = VK_STRUCTURE_TYPE_ATTACHMENT_DESCRIPTION_2;
            aDescriptions[attachment.resolveIndex].format = m_images[attachment.resolveIndex]->getFormat();
            aDescriptions[attachment.resolveIndex].samples = VK_SAMPLE_COUNT_1_BIT;
            aDescriptions[attachment.resolveIndex].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            aDescriptions[attachment.resolveIndex].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            aDescriptions[attachment.resolveIndex].initialLayout = m_images[attachment.resolveIndex]->getInitialLayout();
            aDescriptions[attachment.resolveIndex].finalLayout = m_images[attachment.resolveIndex]->getFinalLayout();
        }
    }

    uint32_t aOffset = 0;
    uint32_t iaOffset = 0;
    uint32_t depOffset = spDependencies.size();
    for(uint32_t sp=0; sp<m_numSubPasses; sp++) {
        auto &subPass = m_subPasses[sp];
        spDescriptions[sp].sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_2;
        spDescriptions[sp].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;

        //subpass dependency for reused depth attachment
        if(m_subPasses[sp].reuseDepthAttachment) {
            spDependencies.resize(depOffset + 1);
            spDependencies[depOffset].sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
            spDependencies[depOffset].srcSubpass = m_subPasses[sp].reuseDepthAttachmentSource;
            spDependencies[depOffset].dstSubpass = sp;
            spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            spDependencies[depOffset].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            spDependencies[depOffset].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
            spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
            depOffset++;
        }

        //subpass inputs
        uint32_t numInputs = subPass.subPassInputs.size();
        std::set<uint32_t> depSrcSubPasses;
        for(uint32_t i=0; i<numInputs; i++) {
            auto &input = subPass.subPassInputs[i];
            auto &source = m_attachments[m_subPasses[input.first].firstAttachment + input.second];
            iaReferences[iaOffset + i].sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2;
            iaReferences[iaOffset + i].attachment = source.mainIndex;
            iaReferences[iaOffset + i].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            iaReferences[iaOffset + i].aspectMask = m_images[source.mainIndex]->getAspectMask();

            if(depSrcSubPasses.find(input.first) == depSrcSubPasses.end()) {
                spDependencies.resize(depOffset + 1);
                spDependencies[depOffset].sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
                spDependencies[depOffset].srcSubpass = input.first;
                spDependencies[depOffset].dstSubpass = sp;
                spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
                spDependencies[depOffset].dstAccessMask = VK_ACCESS_INPUT_ATTACHMENT_READ_BIT;
                spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
                if(input.second < m_subPasses[input.first].numColorAttachments) {
                    spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                    spDependencies[depOffset].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
                } else {
                    spDependencies[depOffset].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
                    spDependencies[depOffset].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                }
                depOffset++;
                depSrcSubPasses.emplace(input.first);
            }
            
        }
        if(numInputs > 0)
        {
            spDescriptions[sp].inputAttachmentCount = numInputs;
            spDescriptions[sp].pInputAttachments = &iaReferences[iaOffset];
            iaOffset += numInputs;
        }

        //external renderpass inputs
        bool colorInput = false;
        bool depthInput = false;
        for(auto &externalInputImage : subPass.externalInputImages) {
            if(externalInputImage.first->getAspectMask() == VK_IMAGE_ASPECT_COLOR_BIT) {
                colorInput = true;
            } else if(externalInputImage.first->getAspectMask() == VK_IMAGE_ASPECT_DEPTH_BIT) {
                depthInput = true;
            }
        }
        if(colorInput || depthInput) {
            spDependencies.resize(depOffset + 1);
            spDependencies[depOffset].sType = VK_STRUCTURE_TYPE_SUBPASS_DEPENDENCY_2;
            spDependencies[depOffset].srcSubpass = VK_SUBPASS_EXTERNAL;
            spDependencies[depOffset].dstSubpass = sp;
            if(colorInput) {
                spDependencies[depOffset].srcStageMask |= VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
                spDependencies[depOffset].srcAccessMask |= VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            }
            if(depthInput) {
                spDependencies[depOffset].srcStageMask |= VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
                spDependencies[depOffset].srcAccessMask |= VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            }
            spDependencies[depOffset].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            spDependencies[depOffset].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            spDependencies[depOffset].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
            depOffset++;
        }

        //attachment definitions
        uint32_t maOffset = 0;
        for(uint32_t a=0; a<subPass.numAttachments; a++) {
            auto &attachment = m_attachments[subPass.firstAttachment + a];

            aReferences[aOffset + a].sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2;
            aReferences[aOffset + a].attachment = attachment.mainIndex;
            aReferences[aOffset + a].layout = m_images[attachment.mainIndex]->getLayout();
            aReferences[aOffset + a].aspectMask = m_images[attachment.mainIndex]->getAspectMask();
            if(attachment.useMultisampling) {
                aReferences[aOffset + subPass.numAttachments + maOffset].sType = VK_STRUCTURE_TYPE_ATTACHMENT_REFERENCE_2;
                if(attachment.hasResolve) {
                    aReferences[aOffset + subPass.numAttachments + maOffset].attachment = attachment.resolveIndex;
                    aReferences[aOffset + subPass.numAttachments + maOffset].layout = m_images[attachment.resolveIndex]->getLayout(); //VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                    aReferences[aOffset + subPass.numAttachments + maOffset].aspectMask = m_images[attachment.resolveIndex]->getAspectMask();
                } else {
                    aReferences[aOffset + subPass.numAttachments + maOffset].attachment = VK_ATTACHMENT_UNUSED;
                }
                maOffset++;
            }

        }
        spDescriptions[sp].colorAttachmentCount = subPass.numColorAttachments;
        spDescriptions[sp].pColorAttachments = &aReferences[aOffset];

        VkSubpassDescriptionDepthStencilResolve depthResolve{};
        if(subPass.useDepth) {
            spDescriptions[sp].pDepthStencilAttachment = &aReferences[aOffset + subPass.numColorAttachments];
            if(m_attachments[subPass.firstAttachment + subPass.numColorAttachments].hasResolve) {
                if(!m_context->deviceExtensionEnabled(Context::Extension::depthStencilResolve)) {
                    throw std::runtime_error("RENDER OUTPUT ERROR: Depth stencil resolve device extension is not enabled.");
                }
                
                depthResolve.sType = VK_STRUCTURE_TYPE_SUBPASS_DESCRIPTION_DEPTH_STENCIL_RESOLVE;
                depthResolve.depthResolveMode = VK_RESOLVE_MODE_MAX_BIT;
                depthResolve.pDepthStencilResolveAttachment = &aReferences[aOffset + subPass.numAttachments + maOffset - 1];
                spDescriptions[sp].pNext = &depthResolve;
            }
        }
        if(subPass.reuseDepthAttachment) {
            spDescriptions[sp].pDepthStencilAttachment = spDescriptions[subPass.reuseDepthAttachmentSource].pDepthStencilAttachment;
        }
        if(maOffset > 0) {
            spDescriptions[sp].pResolveAttachments = &aReferences[aOffset + subPass.numAttachments];
        }
        aOffset += subPass.numAttachments + maOffset;

    }

    VkRenderPassCreateInfo2 renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO_2;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(aDescriptions.size());
    renderPassInfo.pAttachments = aDescriptions.data();
    renderPassInfo.subpassCount = m_numSubPasses;
    renderPassInfo.pSubpasses = spDescriptions.data();
    renderPassInfo.dependencyCount = static_cast<uint32_t>(spDependencies.size());
    if(!spDependencies.empty()) {
        renderPassInfo.pDependencies = spDependencies.data();
    }

    auto createRenderPass2Func = (PFN_vkCreateRenderPass2KHR)m_context->getExtensionFunction("vkCreateRenderPass2KHR");
    if(createRenderPass2Func == nullptr || createRenderPass2Func(m_context->getDevice(), &renderPassInfo, nullptr, &m_renderPass) != VK_SUCCESS) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Could not create render pass.");
    }
}

void RenderOutput::createFramebuffers() {
    m_frameBuffers.resize(m_numFramesInFlight);
    for(uint32_t f=0; f<m_numFramesInFlight; f++) {
        std::vector<VkImageView> aViews(m_numAttachments + m_numResolveImages);
        for(uint32_t i=0; i<m_images.size(); i++) {
            aViews[i] = m_images[i]->getView(f);
        }

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = m_renderPass;
        framebufferInfo.attachmentCount = static_cast<uint32_t>(aViews.size());
        framebufferInfo.pAttachments = aViews.data();
        framebufferInfo.width = m_imageExtent.width;
        framebufferInfo.height = m_imageExtent.height;
        framebufferInfo.layers = m_numLayers;

        if(vkCreateFramebuffer(m_context->getDevice(), &framebufferInfo, nullptr, &m_frameBuffers[f]) != VK_SUCCESS) {
            throw std::runtime_error("RENDER PASS ERROR: Could not create framebuffer " + std::to_string(f));
        }
    }
}

void RenderOutput::createInputDescriptors() {
    for(auto &subPass : m_subPasses) {
        if(!subPass.subPassInputs.empty() || !subPass.externalInputImages.empty()) {
            subPass.descriptorSetIndex = m_inputDescriptorSets.size();
            m_inputDescriptorSets.resize(subPass.descriptorSetIndex + 1, DescriptorSet(m_context, m_numFramesInFlight));

            for(auto &input : subPass.subPassInputs) {
                auto &source = m_attachments[m_subPasses[input.first].firstAttachment + input.second];
                m_inputDescriptorSets[subPass.descriptorSetIndex].addInputAttachment(m_images[source.mainIndex]);
            }

            for(auto &inputImage : subPass.externalInputImages) {
                if((inputImage.first->getAspectMask() & VK_IMAGE_ASPECT_COLOR_BIT) > 0 && inputImage.first->getSampleCount() != VK_SAMPLE_COUNT_1_BIT) {
                    m_inputDescriptorSets[subPass.descriptorSetIndex].addSampledImage(inputImage.first);
                } else {
                    m_inputDescriptorSets[subPass.descriptorSetIndex].addCombinedImageSampler(inputImage.first, inputImage.second);
                }
            }

            m_inputDescriptorSets[subPass.descriptorSetIndex].init();
        }
    }
}

void RenderOutput::start(VkCommandBuffer commandBuffer, uint32_t frameIndex) {
    VkRenderPassBeginInfo renderPassBeginInfo{};
    renderPassBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassBeginInfo.framebuffer = m_frameBuffers[frameIndex];
    renderPassBeginInfo.renderArea.offset = {0, 0};
    renderPassBeginInfo.renderArea.extent = m_imageExtent;
    renderPassBeginInfo.clearValueCount = static_cast<std::uint32_t>(m_clearValues.size());
    renderPassBeginInfo.pClearValues = m_clearValues.data();
    renderPassBeginInfo.renderPass = m_renderPass;

    if(m_context->deviceExtensionEnabled(Context::Extension::createRenderPass2)) {
        VkSubpassBeginInfo subPassBeginInfo{};
        subPassBeginInfo.sType = VK_STRUCTURE_TYPE_SUBPASS_BEGIN_INFO;
        subPassBeginInfo.contents = VK_SUBPASS_CONTENTS_INLINE;

        auto beginRenderPass2Func = (PFN_vkCmdBeginRenderPass2KHR)m_context->getExtensionFunction("vkCmdBeginRenderPass2KHR");
        if(beginRenderPass2Func != nullptr) {
            beginRenderPass2Func(commandBuffer, &renderPassBeginInfo, &subPassBeginInfo);
        }
    } else {
        vkCmdBeginRenderPass(commandBuffer, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
    }

    vkCmdSetViewport(commandBuffer, 0, 1, &m_viewport);
    vkCmdSetScissor(commandBuffer, 0, 1, &m_scissor);

    if(!m_customSampleLocations.empty()) {
        VkSampleLocationsInfoEXT sampleLocationsInfo{};
        sampleLocationsInfo.sType = VK_STRUCTURE_TYPE_SAMPLE_LOCATIONS_INFO_EXT;
        sampleLocationsInfo.sampleLocationsPerPixel = m_msaaSampleCount;
        sampleLocationsInfo.sampleLocationGridSize = VkExtent2D{1, 1};
        sampleLocationsInfo.sampleLocationsCount = static_cast<std::uint32_t>(m_customSampleLocations.size());
        sampleLocationsInfo.pSampleLocations = m_customSampleLocations.data();
        auto setSampleLocationsFunc = (PFN_vkCmdSetSampleLocationsEXT)m_context->getExtensionFunction("vkCmdSetSampleLocationsEXT");
        if(setSampleLocationsFunc != nullptr) {
            setSampleLocationsFunc(commandBuffer, &sampleLocationsInfo);
        }
    }

    switchSubPass(commandBuffer, 0);
}

void RenderOutput::switchSubPass(VkCommandBuffer commandBuffer, uint32_t dstSubPass) {
    if(dstSubPass < m_currentSubPass || dstSubPass >= m_numSubPasses) {
        throw std::runtime_error("RENDER OUTPUT ERROR: Subpasses need to be ordered according to how they are used");
    }

    while(m_currentSubPass < dstSubPass) {
        if(m_context->deviceExtensionEnabled(Context::Extension::createRenderPass2)) {
            VkSubpassBeginInfo subPassBeginInfo{};
            subPassBeginInfo.sType = VK_STRUCTURE_TYPE_SUBPASS_BEGIN_INFO;
            subPassBeginInfo.contents = VK_SUBPASS_CONTENTS_INLINE;
            VkSubpassEndInfo subPassEndInfo{};
            subPassEndInfo.sType = VK_STRUCTURE_TYPE_SUBPASS_END_INFO;

            auto nextSubPass2Func = (PFN_vkCmdNextSubpass2KHR)m_context->getExtensionFunction("vkCmdNextSubpass2KHR");
            if(nextSubPass2Func != nullptr) {
                nextSubPass2Func(commandBuffer, &subPassBeginInfo, &subPassEndInfo);
            }
        } else {
            vkCmdNextSubpass(commandBuffer, VK_SUBPASS_CONTENTS_INLINE);
        }

        m_currentSubPass++;
    }
}

void RenderOutput::end(VkCommandBuffer commandBuffer) {
    if(m_context->deviceExtensionEnabled(Context::Extension::createRenderPass2)) {
        VkSubpassEndInfo subPassEndInfo{};
        subPassEndInfo.sType = VK_STRUCTURE_TYPE_SUBPASS_END_INFO;

        auto endRenderPass2Func = (PFN_vkCmdEndRenderPass2KHR)m_context->getExtensionFunction("vkCmdEndRenderPass2KHR");
        if(endRenderPass2Func != nullptr) {
            endRenderPass2Func(commandBuffer, &subPassEndInfo);
        }
    } else {
        vkCmdEndRenderPass(commandBuffer);
    }

    m_currentSubPass = 0;
}

void RenderOutput::cleanUp() {
    for(auto &descriptorSet : m_inputDescriptorSets) {
        descriptorSet.cleanUp();
    }
    vkDestroyRenderPass(m_context->getDevice(), m_renderPass, nullptr);
    for(auto frameBuffer : m_frameBuffers) {
        vkDestroyFramebuffer(m_context->getDevice(), frameBuffer, nullptr);
    }
    for(auto &image : m_images) {
        image->cleanUp(m_context);
    }
}