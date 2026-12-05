#include <iostream>

#include "Context.h"
#include "Camera.h"
#include "StandardRenderers.h"

#include "ResourceLoader.h"

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if(key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
    }
}

int screenWidth = 1680;
int screenHeight = 1050;

std::shared_ptr<Context> context = nullptr;
std::shared_ptr<Camera> camera = nullptr;
std::shared_ptr<Scene> scene = nullptr;

float halton(std::uint32_t index, std::uint32_t base) {
    std::uint32_t power = 1;
    while(power * base <= index) {
        power *= base;
    }

    float result = 0.0f;
    std::uint32_t remainder = index;
    while(remainder > 0) {
        std::uint32_t digit = remainder / power;
        result += static_cast<float>(digit) / static_cast<float>(power * base);
        remainder -= digit * power;
        power /= base;
    }

    return result;
}

int main() {
#ifdef NDEBUG
    bool enableValidationLayers = false;
#else
    bool enableValidationLayers = true;
#endif

    context = std::make_shared<Context>(screenWidth, screenHeight, "Vulkan Transparency Demo", enableValidationLayers);
    glfwSetKeyCallback(context->getWindow().get(), keyCallback);
    glfwSetWindowPos(context->getWindow().get(), 0, 0);

    camera = std::make_shared<Camera>(screenWidth, screenHeight, context->getWindow());
    camera->setPosition(glm::vec3(0.0f, 0.1f, 0.0f));
    camera->setRadius(1.0f);

    scene = std::make_shared<Scene>(camera);
    scene->addEnvironmentMap("sunflowers_puresky_4k.hdr", 180.0f);
    scene->addSun(44.0f, 35.0f, glm::vec3(1.0f), 1.5f);

    auto groundMat = std::make_shared<Material>(glm::vec3(0.44f, 0.39f, 0.46f), 0.9f);
    // groundMat->setDiffuseTexture("brown_mud_dry_diff_4k.jpg");
    // groundMat->setNormalTexture("brown_mud_dry_nor_gl_4k.jpg");
    auto groundMesh = std::make_shared<Mesh>();
    float groundScale = 0.5f;
    groundMesh->addVertex(
        glm::vec3(-groundScale, 0.0f, groundScale),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec2(0.0f, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f));
    groundMesh->addVertex(
        glm::vec3(groundScale, 0.0f, groundScale),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec2(groundScale, 0.0f),
        glm::vec3(1.0f, 0.0f, 0.0f));
    groundMesh->addVertex(
        glm::vec3(groundScale, 0.0f, -groundScale),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec2(groundScale, groundScale),
        glm::vec3(1.0f, 0.0f, 0.0f));
    groundMesh->addVertex(
        glm::vec3(-groundScale, 0.0f, -groundScale),
        glm::vec3(0.0f, 1.0f, 0.0f),
        glm::vec2(0.0f, groundScale),
        glm::vec3(1.0f, 0.0f, 0.0f));
    groundMesh->addIndex(0);
    groundMesh->addIndex(1);
    groundMesh->addIndex(2);
    groundMesh->addIndex(2);
    groundMesh->addIndex(3);
    groundMesh->addIndex(0);
    auto groundNode = std::make_unique<SceneNode>();
    groundNode->addMesh(groundMesh, groundMat);
    scene->addSceneNode(groundNode);

    auto teapotNode = std::make_unique<SceneNode>();
    ResourceLoader::loadModel("teapot", teapotNode);
    teapotNode->setScale(0.1f);
    scene->addSceneNode(teapotNode);

    std::vector<glm::vec3> lightPositions = {
        glm::vec3(0.0f, 0.0f, -0.75f),
        glm::vec3(-0.5f, 0.0f, 1.3f),
        glm::vec3(2.0f, 0.5f, 0.0f)
    };
    std::vector<glm::vec4> lightColors = {
        glm::vec4(1.0f, 1.0f, 1.0f, 3.0f),
        glm::vec4(0.4f, 0.78f, 1.0f, 1.0f),
        glm::vec4(1.0f, 0.63f, 0.3f, 5.0f)
    };
    auto lightsNode = std::make_unique<SceneNode>();
    for(int l=0; l<3; l++) {
        auto sceneNode = std::make_unique<SceneNode>();
        auto light = std::make_unique<Light>(lightPositions[l], -lightPositions[l]);
        light->setRange(3.0f);
        light->setColor(glm::vec3(lightColors[l]));
        light->setIntensity(lightColors[l].w);
        sceneNode->addLight(light);
        lightsNode->addChild(sceneNode);
    }
    scene->addSceneNode(lightsNode);

   ForwardRenderer renderer(context, scene, ForwardRenderer::AntiAliasingMode::morphological);

    // auto camPos = glm::vec3(1.0f, 0.5f, 1.0f);
    // camera->addKeyFrame(0.0, 0.4f * camPos, glm::normalize(-camPos));
    // camera->addKeyFrame(10.0, 0.4f * camPos, glm::normalize(-camPos));

    while(!glfwWindowShouldClose(context->getWindow().get())) {
        glfwPollEvents();
        camera->updateInput(context->getWindow());

        renderer.update();
        renderer.render();
    }
    vkDeviceWaitIdle(context->getDevice());

    renderer.cleanUp();
    scene->cleanUp(context);
    context->cleanUp();

    return 0;
}