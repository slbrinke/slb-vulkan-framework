#include "Material.h"

Material::Material(glm::vec3 color, float roughness) : m_color(color), m_roughness(roughness) {

}

Material::~Material() {

}

bool Material::hasIndex() {
    return m_index != std::numeric_limits<uint32_t>::max();
}

uint32_t Material::getIndex() {
    return m_index;
}

std::string Material::getName() {
    return m_name;
}

MaterialUniforms Material::getUniformData() {
    MaterialUniforms matUniforms {
        m_color,
        m_opacity,
        m_roughness,
        m_metallic,
        m_specular,
        m_specularTint,
        m_sheen,
        m_sheenTint,
        m_translucency,
        -1, //diffuse texture index initialized in the scene
        -1, //normal texture index initialized in the scene
        -1, //roughness texture index initialized in the scene
        -1, //metallic texture index initialized in the scene
        static_cast<std::uint32_t>(m_shadingMode),
    };
    return matUniforms;
}

float Material::getOpacity() {
    return m_opacity;
}

bool Material::hasDiffuseTexture() {
    return !m_diffuseTextureFile.empty();
}

std::string Material::getDiffuseTexture() {
    return m_diffuseTextureFile;
}

bool Material::hasNormalTexture() {
    return !m_normalTextureFile.empty();
}

std::string Material::getNormalTexture() {
    return m_normalTextureFile;
}

bool Material::hasRoughnessTexture() {
    return !m_roughnessTextureFile.empty();
}

std::string Material::getRoughnessTexture() {
    return m_roughnessTextureFile;
}

bool Material::hasMetallicTexture() {
    return !m_metallicTextureFile.empty();
}

std::string Material::getMetallicTexture() {
    return m_metallicTextureFile;
}

void Material::setIndex(uint32_t index) {
    m_index = index;
}

void Material::setName(std::string name) {
    m_name = name;
}

void Material::setShadingMode(ShadingMode mode) {
    m_shadingMode = mode;
}

void Material::setColor(glm::vec3 color) {
    m_color = color;
}

void Material::setColor(float r, float g, float b) {
    m_color = glm::vec3(r, g, b);
}

void Material::setOpacity(float alpha) {
    m_opacity = glm::clamp(alpha, 0.0f, 1.0f);
}

void Material::setRoughness(float roughness) {
    m_roughness = roughness;
}

void Material::setMetallic(float metallic) {
    m_metallic = metallic;
}

void Material::setSpecular(float specular) {
    m_specular = specular;
}

void Material::setSpecularTint(float tint) {
    m_specularTint = tint;
}

void Material::setSheen(float sheen) {
    m_sheen = sheen;
}

void Material::setSheenTint(float tint) {
    m_sheenTint = tint;
}

void Material::setDiffuseTexture(std::string fileName) {
    m_diffuseTextureFile = fileName;
}

void Material::setNormalTexture(std::string fileName) {
    m_normalTextureFile = fileName;
}

void Material::setRoughnessTexture(std::string fileName) {
    m_roughnessTextureFile = fileName;
}

void Material::setMetallicTexture(std::string fileName) {
    m_metallicTextureFile = fileName;
}

std::shared_ptr<Material> Material::copy() {
    auto duplicate = std::make_shared<Material>(m_color, m_roughness);
    duplicate->setOpacity(m_opacity);
    duplicate->setMetallic(m_metallic);
    duplicate->setSpecular(m_specular);
    duplicate->setSpecularTint(m_specularTint);
    duplicate->setSheen(m_sheen);
    duplicate->setSheenTint(m_sheenTint);
    if(hasDiffuseTexture()) {
        duplicate->setDiffuseTexture(m_diffuseTextureFile);
    }
    if(hasNormalTexture()) {
        duplicate->setNormalTexture(m_normalTextureFile);
    }
    if(hasRoughnessTexture()) {
        duplicate->setRoughnessTexture(m_roughnessTextureFile);
    }
    if(hasMetallicTexture()) {
        duplicate->setMetallicTexture(m_metallicTextureFile);
    }
    return duplicate;
}