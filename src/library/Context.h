#ifndef SLBVULKAN_CONTEXT_H
#define SLBVULKAN_CONTEXT_H

#include <memory>
#include <vector>
#include <array>
#include <set>
#include <string>
#include <stdexcept>
#include <iostream>

#define VK_USE_PLATFORM_WIN32_KHR
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

/**
 * Destructor for the glfw window.
 * Required to store it using smart pointers.
 */
struct DestroyGLFWwindow {
    void operator()(GLFWwindow* ptr) {
        glfwDestroyWindow(ptr);
    }
};

/** Names of the relevant vulkan validation layers */
const std::vector<const char*> validationLayers = {
        "VK_LAYER_KHRONOS_validation"
};

/**
 * Queue family indices suitable for compute, graphics, and present queue.
 * 
 * Always in the context of a physical device.
 * The indices refer to the order in which queue families are listed by vkGetPhysicalDeviceQueueFamilyProperties.
 */
struct QueueFamilyIndices {
    uint32_t computeAndGraphicsIndex = static_cast<uint32_t>(-1); /**< Index of the queue family used for compute and graphics commands */
    bool computeAndGraphicsFound = false; /**< True if the physical device supports a queue family suitable for compute and graphics commands */
    uint32_t presentIndex = static_cast<uint32_t>(-1); /**< Index of the queue family used as present queue */
    bool presentFound = false; /**< True if the physical device supports a queue family suitable as a present queue */
};

/**
 * Properties of a physical device relevant for the creation of a swap chain.
 */
struct SwapChainSupport {
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

/**
 * Pass on debug output from the vulkan debug messenger.
 * 
 * @param messgeSeverity characterizes how important the message is
 * @param messageType distinguished between general, validation, and performance messages
 * @param pCallbackData main message info
 * @param pUserData custom debug info
 */
static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData);

/**
 * Vulkan context required for all simulation and rendering.
 * 
 * Manages glfw window and vulkan surface and sets up instance, device, etc.
 * Code mainly follows the vulkan tutorial by Alexander Overvoorde: https://vulkan-tutorial.com/
 */
class Context {
public:
    /**
     * Vulkan device extensions required to enable certain functionalities.
     */
    enum class Extension {
        swapChainKhr, /**< VK_KHR_swapchain: required to use VkSwapchainKHR (which all renderers do) */
        hostQueryReset, /**< VK_EXT_host_query_reset: required to reset queries from the host side */
        createRenderPass2, /**> VK_KHR_create_renderpass2: required to use extendable VkRenderPass */
        depthStencilResolve, /**< VK_KHR_depth_stencil_resolve: required to resolve multisampled depth and stencil attachments */
        sampleLocations /**< VK_EXT_sample_locations: required to define custom sample locations from the host side */
    };

    /**
     * Initialize render context with instance, devices, window, and surface.
     * 
     * @param width width of the display window in number of pixels
     * @param height height of the display window in number of pixels
     * @param title name displayed in the window header and stored in the application info
     * @param enableValidationLayers if true vulkan validation layers are activated
     * @param additionalExtensions set of additional device extensions to enable at device creation
     */
    Context(int width, int height, const char* title, bool enableValidationLayers, std::set<Extension> &additionalExtensions = std::set<Extension>());
    ~Context();

    /**
     * Return a reference to the unique pointer storing the glfw window.
     */
    std::unique_ptr<GLFWwindow, DestroyGLFWwindow> &getWindow();

    /**
     * Return the vulkan handle of the surface used as an interface between swap chain and glfw window.
     */
    VkSurfaceKHR getSurface();

    /**
     * Return the vulkan handle of the logical device managing vulkan use for the entire application.
     */
    VkDevice getDevice();

    /**
     * Return the vulkan handle of the command pool that all commands are allocated from.
     */
    VkCommandPool getCommandPool();

    /**
     * Return the vulkan handle of the queue used for compute commands.
     */
    VkQueue getComputeQueue();

    /**
     * Return the vulkan handle of the queue used for graphics commands.
     */
    VkQueue getGraphicsQueue();

    /**
     * Return the vulkan handle of the present queue.
     */
    VkQueue getPresentQueue();

    /**
     * Return the indices of the queue families used by the selected physical device.
     * 
     * The first index refers to the queue family suitable for compute and graphics commands.
     * The second index referes to the family of the present queue.
     * Both indices refer to the order listed by vkGetPhysicalDeviceQueueFamilyProperties.
     */
    std::array<uint32_t,2> getQueueFamilyIndices();

    /**
     * Return the properties of the selected physical device relevan for swap chain creation.
     */
    SwapChainSupport getSwapChainSupport();

    /**
     * Return the maximum number of samples used when sampling a texture.
     */
    float getMaxSamplerAnisotropy();

    /**
     * Check if a given MSAA sample count is supported by the physical device.
     * 
     * @param sampleCount vulkan flags for a number of samples per pixel
     * @return true if the sample count can be used for MSAA
     */
    bool sampleCountSupported(VkSampleCountFlagBits sampleCount);

    /**
     * Look up the address of a vulkan extension function.
     * 
     * Necessary to call extension functions, which are not automatically loaded.
     * 
     * @param funcionName name of the extension function
     */
    PFN_vkVoidFunction getExtensionFunction(const char *functionName);

    /**
     * Check if a given device extension is currently enabled.
     * 
     * @param deviceExtension vulkan device extension
     * @return true if the extension can be used
     */
    bool deviceExtensionEnabled(Extension deviceExtension);

    /**
     * Choose a memory type matching the properties of the selected physical device
     * 
     * Typical VkMemoryPropertyFlags include VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, etc.
     * 
     * @param typeFilter selection of memory types to choose from (encoded as a bit mask)
     * @param properties requirements the memory type has to meet
     * @return suitable memory type 
     */
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);

    /**
     * Choose an image format matching the memory properties of the selected physical device.
     * 
     * @param candidates selection of image formats to choose from
     * @param tiling arrangement of texel blocks the format has to match
     * @param features bitmaks of features the format capabilities have to match
     * @return suitable image format
     */
    VkFormat findSupportedFormat(const std::vector<VkFormat> &candidates, VkImageTiling tiling, VkFormatFeatureFlags features);

    /**
     * Create a temporary command buffer for one-off GPU operations.
     * 
     * Used to copy a buffer, transition the layout of an image, etc.
     * 
     * @return vulkan handle of the new command buffer
     */
    VkCommandBuffer startSingleCommand();

    /**
     * Finalize a one-off operation initiated by startSingleCommand.
     * 
     * Submits the commands to the graphics queue and destroys the command buffer.
     * 
     * @param commandBuffer vulkan handle of the command buffer
     */
    void endSingleCommand(VkCommandBuffer commandBuffer);

    /**
     * Create a vulkan buffer and allocate and bind buffer memory.
     * 
     * @param size memory size allocated for the buffer
     * @param usage vulkan flags indicating the purpose of the buffer
     * @param properties properties the allocated memory has to fulfil
     * @param[out] buffer reference to the variable the buffer handle will be stored in
     * @param[out] bufferMemory reference to the variable the buffer memory be stored in
     */
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer &buffer, VkDeviceMemory &bufferMemory);

    /**
     * Copy the contents of one buffer into another one.
     * 
     * @param srcBuffer source buffer to copy from
     * @param dstBuffer destination buffer to copy to
     * @param size buffer size
     */
    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);

    /**
     * Destroy all vulkan components.
     * 
     * Command pool, logical device, surface, debug messenger and instance are destroyed in reverse order of creation.
     */
    void cleanUp();

private:
    /**
     * Create a glfw window to render to.
     * 
     * @param width width of the window in number of pixels
     * @param height height of the window in number of pixels
     * @param title name displayed in the window header
     */
    void createWindow(int width, int height, const char* title);

    /**
     * Create vulkan instance, debug messenger, and surface.
     * 
     * Instance extensions required by glfw and debug messenger are enabled.
     * If validation layers are enabled a debug messenger is set up with debugCallback.
     * Lastly the vulkan surface is created.
     * 
     * @param title name stored in the application info
     * @param enableValidationLayers if true vulkan validation layers are activated
     */
    void createInstance(const char* title, bool enableValidationLayers);

    /**
     * Query the queue families supported by a physical device.
     * 
     * Find queue families suitable for compute, graphics, and present queue.
     * Rendering and compute use the same queue to keep synchronization simple.
     * Present is handled by a separate queue.
     * 
     * @param device physical device checked for queue family support
     * @return struct containing the queue family indices if found
     */
    QueueFamilyIndices findQueueFamilyIndices(VkPhysicalDevice device);

    /**
     * Check if a physical device is suitable for swap chain creation.
     * 
     * @param device physical device checked for swap chain support
     */
    SwapChainSupport querySwapChainSupport(VkPhysicalDevice device);

    /**
     * Provide the name characterizing a given device extension.
     * 
     * @param extension vulkan device extension
     * @return vukan extension name identifying the extension at device creation
     */
    const char* getExtensionName(Extension extension);

    /**
     * Check if a physical device can be used in this context.
     * 
     * The device has to be a GPU that supports geometry shaders.
     * It has to provide the necessary queues and swap chain support and support the required device extensions.
     * 
     * @param device physical device
     */
    bool isDeviceSuitable(VkPhysicalDevice device);

    /**
     * Find a suitable physical device on the computer.
     * 
     * Additional information such as maximum sampler anisotropy, MSAA samples, and timestamp period is stored.
     */
    void pickPhysicalDevice();

    /**
     * Create logical device to communicate with the physical device.
     * 
     * Device features that are enabled include:
     * multiview rendering to be able to render to multiple image views in a single renderpass,
     * query reset to measure rendering time.
     * After creation the three queues are requested from the logical device.
     * 
     * @param enableValidationLayers if true vulkan validation layers are activated
     */
    void createLogicalDevice(bool enableValidationLayers);

    /**
     * Create a command pool that compute and graphics commands can be allocated from later.
     */
    void createCommandPool();

    VkInstance m_instance = VK_NULL_HANDLE; /**< Vulkan instance as a base for the entire application */
    VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE; /**< Vulkan debug messenger handling the callback for debug output */
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE; /**< Vulkan representation of the physical device the application runs on */
    VkDevice m_logicalDevice = VK_NULL_HANDLE; /**< Logical device as interface for the physical device */

    std::set<Extension> m_deviceExtensions{Extension::swapChainKhr}; /**< Vulkan device extensions enabled when the physical device is created */

    std::unique_ptr<GLFWwindow, DestroyGLFWwindow> m_window = nullptr; /**< Glfw window to display rendered images */
    VkSurfaceKHR m_surface = VK_NULL_HANDLE; /**< Vulkan surface connecting rendered images with the output window */

    QueueFamilyIndices m_queueFamilyIndices; /**< Vulkan queue family indices of the selected physical device */
    VkQueue m_computeQueue = VK_NULL_HANDLE; /**< Vulkan queue used for compute commands */
    VkQueue m_graphicsQueue = VK_NULL_HANDLE; /**< Vulkan queue used for graphics commands */
    VkQueue m_presentQueue = VK_NULL_HANDLE; /**< Vulkan present queue */

    VkCommandPool m_commandPool = VK_NULL_HANDLE; /**< Pool to allocate vulkan commands from. */

    float m_maxSamplerAnisotropy = 0.0f; /**< Maximum number of samples used when sampling a texture */
    VkSampleCountFlags m_availableSampleCounts = VK_SAMPLE_COUNT_1_BIT; /**< Bitflag indicating all supported sample counts for MSAA */
    float m_timeStampPeriod = 0.0f; /**< Number of nanoseconds required for a timestamp to be incremented by 1 */
};

#endif //SLBVULKAN_CONTEXT_H