#include "DrawCollector.h"

void DrawCollector::update(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout) {
    m_commandBuffer = commandBuffer;
    m_pipelineLayout = pipelineLayout;
}

SingleMeshDrawCollector::SingleMeshDrawCollector(std::shared_ptr<Mesh> &mesh)
: DrawCollector(), m_mesh(mesh) {
    if(!m_mesh->hasBuffers()) {
        throw std::runtime_error("DRAW COLLECTOR ERROR: Cannot render mesh without initialized buffers.");
    }
}

void SingleMeshDrawCollector::setNumInstances(std::uint32_t numInstances) {
    m_numInstances = numInstances;
}

void SingleMeshDrawCollector::draw() {
    m_mesh->render(m_commandBuffer, m_numInstances);
}

SceneDrawCollector::SceneDrawCollector(std::shared_ptr<Scene> &scene)
: DrawCollector(), m_scene(scene) {

}

void SceneDrawCollector::draw() {
    drawNode(m_scene->getRootNode());
}

void SceneDrawCollector::drawNode(std::unique_ptr<SceneNode> &node, glm::mat4 parentModel) {
    auto model = parentModel * node->getModelMatrix();
    doDrawNode(node, model);

    for(auto &child : node->getChildren()) {
        drawNode(child, model);
    }
}

SceneMeshDrawCollector::SceneMeshDrawCollector(std::shared_ptr<Scene> &scene)
: SceneDrawCollector(scene) {

}

void SceneMeshDrawCollector::setNumInstances(std::uint32_t numInstances) {
    m_numInstances = numInstances;
}

void SceneMeshDrawCollector::setFilterFlags(std::uint32_t flags) {
    m_filterFlags = flags;
}

void SceneMeshDrawCollector::draw() {
    if((m_filterFlags & renderEnvironmentMap) > 0 && m_scene->hasEnvironmentMap()) {
        drawEnvironmentMap(m_scene->getEnvironmentMap());
    }

    __super::draw();
}

void SceneMeshDrawCollector::doDrawNode(std::unique_ptr<SceneNode> &node, glm::mat4 model) {
    if(node->hasMesh()) {
        auto opacity = node->getMaterial()->getOpacity();
        auto test = m_filterFlags & 0b0010;
        if(opacity == 0.0f
        || ((m_filterFlags & renderOpaqueGeometry) == 0 && opacity == 1.0f)
        || ((m_filterFlags & renderTransparentGeometry) == 0 && opacity < 1.0f)) {
            return;
        }

        SceneNodeConstants constants {
            model,
            node->getMaterial()->getIndex(),
            1
        };
        vkCmdPushConstants(m_commandBuffer, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SceneNodeConstants), &constants);

        node->getMesh()->render(m_commandBuffer, m_numInstances);
    }
}

void SceneMeshDrawCollector::drawEnvironmentMap(std::unique_ptr<SceneNode> &node) {
    if(node->hasMesh()) {
        SceneNodeConstants constants {
            node->getModelMatrix(),
            node->getMaterial()->getIndex(),
            1
        };
        vkCmdPushConstants(m_commandBuffer, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SceneNodeConstants), &constants);

        node->getMesh()->render(m_commandBuffer, m_numInstances);
    }
}

SceneLightProxyDrawCollector::SceneLightProxyDrawCollector(std::shared_ptr<Scene> &scene, std::vector<std::shared_ptr<Mesh>> &lightProxies)
: SceneDrawCollector(scene), m_lightProxies(lightProxies) {

}

void SceneLightProxyDrawCollector::doDrawNode(std::unique_ptr<SceneNode> &node, glm::mat4 model) {
    if(node->hasLight()) {
        SceneNodeConstants constants {
            node->getLight()->getProxyModel(model),
            node->getLight()->getIndex(),
            1
        };
        vkCmdPushConstants(m_commandBuffer, m_pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SceneNodeConstants), &constants);

        if(node->getLight()->isDirectionalLight()) {
            m_lightProxies[static_cast<size_t>(Light::Type::directionalLight)]->render(m_commandBuffer, 1);
        } else if(node->getLight()->isPointLight()) {
            m_lightProxies[static_cast<size_t>(Light::Type::pointLight)]->render(m_commandBuffer, 1);
        } else { //spot light
            m_lightProxies[static_cast<size_t>(Light::Type::spotLight)]->render(m_commandBuffer, 1);
        }
    }
}