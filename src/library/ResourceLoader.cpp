#include "ResourceLoader.h"

std::vector<char> ResourceLoader::loadFile(const std::string &fileName) {
    std::ifstream file(std::string(RESOURCE_DIR) + "/shaders/spir-v/" + fileName, std::ios::ate | std::ios::binary);
    if(!file.is_open()) {
        throw std::runtime_error("RESOURCE LOADER ERROR: Could not read file: " + fileName);
    }

    auto fileSize = (size_t) file.tellg();
    std::vector<char> buffer(fileSize);
    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    std::cout << "   RESOURCE LOADER: Loaded file " << fileName << " with size " << buffer.size() << std::endl;

    return buffer;
}

void ResourceLoader::findRequiredDescriptorSets(const std::string &fileName, std::vector<uint32_t> &requiredDescriptorSets) {
    std::ifstream file(std::string(RESOURCE_DIR) + "/shaders/" + fileName, std::ios::ate | std::ios::binary);
    if(!file.is_open()) {
        throw std::runtime_error("RESOURCE LOADER ERROR: Could not read file: " + fileName);
    }

    file.seekg(0);
    std::string line;
    while(std::getline(file, line)) {
        if(!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if(line.substr(0, 8) == "#include") {
            auto descriptorName = line.substr(9, line.length() - 9);
            auto absoluteIndex = getDescriptorSetIndex(descriptorName);
            
            size_t setIndex = 0;
            while(setIndex < requiredDescriptorSets.size() && requiredDescriptorSets[setIndex] < absoluteIndex) {
                setIndex++;
            }
            if(setIndex == requiredDescriptorSets.size()) {
                requiredDescriptorSets.emplace_back(absoluteIndex);
            } else if(requiredDescriptorSets[setIndex] != absoluteIndex) {
                requiredDescriptorSets.insert(requiredDescriptorSets.begin() + setIndex, absoluteIndex);
            }
        }
    }
}

uint32_t ResourceLoader::getDescriptorSetIndex(std::string descriptorName) {
    if(descriptorName == "Camera" || descriptorName == "Renderer" || descriptorName == "Simulation") {
        return 0;

    } else if(descriptorName == "Materials" || descriptorName == "Lights" || descriptorName == "SceneCounts"
        || descriptorName == "Textures" || descriptorName == "SceneNodeConstants") {
        return 1;

    } else if(descriptorName == "Nodes" || descriptorName == "PlantSpecies" || descriptorName == "PlantPrototypes" || descriptorName == "PlantModules") {
        return 2;

    } else if(descriptorName == "VoxelCount" || descriptorName == "VoxelFill" || descriptorName == "VoxelData") {
        return 3;

    } else if(descriptorName == "ShadowMaps" || descriptorName == "GBuffer" || descriptorName == "ShadingResult") {
        return 4;

    }
    
    throw std::runtime_error("RESOURCE LOADER ERROR: There is no descriptor with the name " + descriptorName);
}

std::string ResourceLoader::compileShader(const std::string &fileName, std::vector<uint32_t> &requiredDescriptorSets, std::vector<uint32_t> &sceneCounts) {
    auto slashPos = fileName.find_last_of('/');
    auto periodPos = fileName.find_last_of('.');

    //load input file
    std::ifstream inputFile(std::string(RESOURCE_DIR) + "/shaders/" + fileName, std::ios::ate | std::ios::binary);
    if(!inputFile.is_open()) {
        throw std::runtime_error("RESOURCE LOADER ERROR: Could not read file: " + fileName);
    }

    //write to output file
    std::ofstream outputFile;
    auto isolatedName = fileName.substr(slashPos + 1, fileName.length() - slashPos - 1);
    outputFile.open(std::string(RESOURCE_DIR) + "/shaders/used/" + isolatedName, std::ios::out);

    inputFile.seekg(0);
    std::string line;
    while(std::getline(inputFile, line)) {
        if(!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if(line.substr(0, 8) == "#include") {
            auto descriptorName = line.substr(9, line.length() - 9);
            auto absoluteIndex = getDescriptorSetIndex(descriptorName);

            uint32_t setIndex = 0;
            while(setIndex < requiredDescriptorSets.size() && requiredDescriptorSets[setIndex] < absoluteIndex) {
                setIndex++;
            }
            outputFile << getDescriptorText(descriptorName, setIndex, sceneCounts);
            
        } else {
            outputFile << line << "\n";
        }
    }
    inputFile.close();
    outputFile.close();

    //name of the compiled spv file
    auto compiledName = fileName.substr(slashPos + 1, periodPos - slashPos - 1)
            + std::string(1, std::toupper(fileName[periodPos + 1])) + fileName.substr(periodPos + 2, fileName.length())
            + ".spv";

    //compile
    std::string command = std::string(SHADER_COMPILER) + " ";
    command = command + RESOURCE_DIR + "/shaders/used/" + isolatedName;
    command = command + " -o ";
    command = command + RESOURCE_DIR + "/shaders/spir-v/" + compiledName;
    system(command.c_str());

    return compiledName;
}

std::string ResourceLoader::getDescriptorText(std::string descriptorName, uint32_t setIndex, std::vector<uint32_t> &sceneCounts) {
    if(descriptorName == "Camera") {
        return "layout(set = " + std::to_string(setIndex) + ", binding = 0) uniform CameraUniforms {\n"
        + "   mat4 view;\n"
        + "   mat4 projection;\n"
        + "   float screenWidth;\n"
        + "   float screenHeight;\n"
        + "   float nearDepth;\n"
        + "   float farDepth;\n"
        + "}camera;\n\n";
    } else if(descriptorName == "Renderer") {
        return "layout(set = " + std::to_string(setIndex) + ", binding = 1) uniform RendererUniforms {\n"
        + "   bool useEnvMap;\n"
        + "   float envMapOffset;\n"
        + "   bool renderShadows;\n"
        + "   uint shadowMapSize;\n"
        + "   float pi;\n"
        + "   float inversePi;\n"
        + "   float epsilon;\n"
        + "   float pad;\n"
        + "}renderer;\n\n";
    } else if(descriptorName == "Simulation") {
        return "layout(set = " + std::to_string(setIndex) + ", binding = 2) uniform SimulationUniforms {\n"
        + "   vec3 sceneSize;\n"
        + "   float currTime;\n"
        + "   ivec3 numVoxels;\n"
        + "   float deltaTime;\n"
        + "   vec3 voxelSize;\n"
        + "   uint maxCandidates;\n"
        + "}simulation;\n\n";
    } else if(descriptorName == "Materials") {
        return std::string("struct Material {\n")
        + "   vec3 color;\n"
        + "   float alpha;\n"
        + "   float roughness;\n"
        + "   float metallic;\n"
        + "   float specular;\n"
        + "   float specularTint;\n"
        + "   float sheen;\n"
        + "   float sheenTint;\n"
        + "   float translucency;\n"
        + "   int diffuseTextureIndex;\n"
        + "   int normalTextureIndex;\n"
        + "   int roughnessTextureIndex;\n"
        + "   int metallicTextureIndex;\n"
        + "   uint shadingMode;\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 0) uniform MaterialUniforms {\n"
        + "   Material materials[" + std::to_string(sceneCounts[0]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "Lights") {
        return std::string("struct Light {\n")
        + "   vec3 position;\n"
        + "   float range;\n"
        + "   vec3 direction;\n"
        + "   float cosSpotAngle;\n"
        + "   vec3 color;\n"
        + "   float intensity;\n"
        + "   mat4 shadowView;\n"
        + "   mat4 shadowProj;\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 1) uniform LightUniforms {\n"
        + "   Light lights[" + std::to_string(sceneCounts[1]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "SceneCounts") {
        return std::string("layout(set = " + std::to_string(setIndex) + ", binding = 2) buffer PreviousSceneCountBuffer {\n")
        + "   uint prevSceneCounts[];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 3) buffer CurrentSceneCountBuffer {\n"
        + "   uint currSceneCounts[];\n"
        + "};\n\n";
    } else if(descriptorName == "Textures" && sceneCounts[2] > 0) {
        return std::string("layout(set = " + std::to_string(setIndex) + ", binding = 4) uniform sampler2D materialTextures[" + std::to_string(sceneCounts[2]) + "];\n\n");
    } else if(descriptorName == "SceneNodeConstants") {
        return std::string("layout(push_constant, std430) uniform SceneNodeConstants {\n")
        + "   mat4 model;\n"
        + "   uint currentIndex;\n"
        + "   uint renderFlags;\n"
        + "};\n\n";
    } else if(descriptorName == "Nodes") {
        return std::string("struct Node {\n")
        + "   uint status;\n"
        + "   float age;\n"
        + "   uint ref1;\n"
        + "   uint ref2;\n"
        + "   uint order;\n"
        + "   uint parentIndex;\n"
        + "   uint numChildren;\n"
        + "   uint childIndices[5];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 0) buffer PreviousNodeBuffer {\n"
        + "   Node prevNodes[" + std::to_string(sceneCounts[4]) + "];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 1) buffer CurrentNodeBuffer {\n"
        + "   Node currNodes[" + std::to_string(sceneCounts[4]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "PlantSpecies") {
        return std::string("struct PlantSpecies {\n")
        + "   uint numPrototypes;\n"
        + "   uint firstPrototype;\n"
        + "   uint maxModuleOrder;\n"
        + "   uint maxNodeChildren;\n"
        + "   float minExtent;\n"
        + "   float maxExtent;\n"
        + "   float minRadius;\n"
        + "   float maxRadius;\n"
        + "   float sizeDecrease[5];\n"
        + "   float branchingThetas[5];\n"
        + "   float branchingPhis[5];\n"
        + "   float gravitropism;\n"
        + "   float growthSpeed;\n"
        + "   float maxModuleAge;\n"
        + "   float maxNodeAge;\n"
        + "   uint maturityOrder;\n"
        + "   float initialLambda;\n"
        + "   float matureLambda;\n"
        + "   float minVigor;\n"
        + "   uint maxRotChanges;\n"
        + "   float rotChangeAngle;\n"
        + "   float pad1;\n"
        + "   float pad2;\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 2) uniform PlantSpeciesUniforms {\n"
        + "   PlantSpecies plantSpecies[" + std::to_string(sceneCounts[5]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "PlantPrototypes") {
        return std::string("struct Prototype {\n")
        + "   float lambda;\n"
        //+ "   float determinacy;\n"
        + "   uint numNodes;\n"
        + "   uint firstNode;\n"
        + "   uint numBuds;\n"
        + "   uint budIndices[8];\n"
        + "   float initialBudWeights[8];\n"
        + "   float matureBudWeights[8];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 3) uniform PlantPrototypeUniforms {\n"
        + "   Prototype plantPrototypes[" + std::to_string(sceneCounts[6]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "PlantModules") {
        return std::string("struct Module {\n")
        + "   vec3 position;\n"
        + "   uint status;\n"
        + "   vec3 rotation;\n"
        + "   float age;\n"
        + "   vec3 center;\n"
        + "   float radius;\n"
        + "   float maxFlux;\n"
        + "   float vigor;\n"
        + "   uint numRotChanges;\n"
        + "   uint order;\n"
        + "   uint speciesIndex;\n"
        + "   uint prototypeIndex;\n"
        + "   uint parentIndex;\n"
        + "   uint numChildren;\n"
        + "   uint childIndices[8];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 4) buffer PreviousModuleBuffer {\n"
        + "   Module prevModules[" + std::to_string(sceneCounts[8]) + "];\n"
        + "};\n\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 5) buffer CurrentModuleBuffer {\n"
        + "   Module currModules[" + std::to_string(sceneCounts[8]) + "];\n"
        + "};\n\n";
    } else if(descriptorName == "VoxelCount") {
        return std::string("layout(set = " + std::to_string(setIndex) + ", binding = 0) buffer VoxelCountBuffer {\n")
        + "   uint voxelCount[];\n"
        + "};\n\n";
    } else if(descriptorName == "VoxelFill") {
        return std::string("layout(set = " + std::to_string(setIndex) + ", binding = 1) buffer VoxelFillBuffer {\n")
        + "   uint voxelFill[];\n"
        + "};\n\n";
    } else if(descriptorName == "VoxelData") {
        return std::string("layout(set = " + std::to_string(setIndex) + ", binding = 2) buffer VoxelDataBuffer {\n")
        + "   uint voxelData[];\n"
        + "};\n\n";
    } else if(descriptorName == "ShadowMaps") {
        return "layout(set = " + std::to_string(setIndex) + ", binding = 0) uniform sampler2DArray shadowMaps;\n\n";
    } else if(descriptorName == "GBuffer") {
        return "layout(input_attachment_index = 0, set = " + std::to_string(setIndex) + ", binding = 0) uniform subpassInputMS gBufferNormals;\n"
        + "layout(input_attachment_index = 1, set = " + std::to_string(setIndex) + ", binding = 1) uniform subpassInputMS gBufferMaterials1;\n"
        + "layout(input_attachment_index = 2, set = " + std::to_string(setIndex) + ", binding = 2) uniform subpassInputMS gBufferMaterials2;\n"
        + "layout(input_attachment_index = 3, set = " + std::to_string(setIndex) + ", binding = 3) uniform subpassInputMS gBufferDepth;\n"
        + "layout(set = " + std::to_string(setIndex) + ", binding = 4) uniform sampler2DArray shadowMaps;\n\n";
    } else if(descriptorName == "ShadingResult") {
        return "layout(input_attachment_index = 0, set = " + std::to_string(setIndex) + ", binding = 0) uniform subpassInputMS shadingResult;\n\n";
    }

    throw std::runtime_error("RESOURCE LOADER ERROR: There is no descriptor with name " + descriptorName);
}

void ResourceLoader::loadModel(const std::string &fileName, std::unique_ptr<SceneNode> &parent) {
    //load materials first
    std::vector<std::shared_ptr<Material>> materials;

    size_t startPos, endPos;

    std::ifstream mtlFile(std::string(RESOURCE_DIR) + "/models/" + fileName + ".mtl", std::ios::ate | std::ios::binary);
    if(!mtlFile.is_open()) {
        throw std::runtime_error("RESOURCE LOADER ERROR: Could not read file: " + fileName + ".mtl");
    }

    mtlFile.seekg(0);
    std::string line;
    while(std::getline(mtlFile, line)) {
        if(!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if(line.substr(0, 6) == "newmtl") {
            materials.emplace_back(std::make_shared<Material>());
            materials.back()->setName(line.substr(7));

        } else if(line.substr(0, 2) == "Kd") {
            materials.back()->setColor(textToVec3(line.substr(3)));

        } else if(line.substr(0, 6) == "map_Kd") {
            startPos = line.find_last_of('/');
            materials.back()->setDiffuseTexture(line.substr(startPos+1));
        } else if(line.substr(0, 2) == "Ks") {
            auto specular = textToVec3(line.substr(3));
            materials.back()->setSpecular((specular.x + specular.y + specular.z) / 3.0f);

        } else if(line.substr(0, 2) == "Ns") {
            materials.back()->setRoughness(1.0f - 0.001f * std::stof(line.substr(3)));

        } else if(line.substr(0, 6) == "map_Ns") {
            startPos = line.find_last_of('/');
            materials.back()->setRoughnessTexture(line.substr(startPos+1));

        } else if(line.substr(0, 8) == "map_refl") {
            startPos = line.find_last_of('/');
            materials.back()->setMetallicTexture(line.substr(startPos+1));

        } else if(line.substr(0, 8) == "map_Bump") {
            startPos = line.find_last_of('/');
            materials.back()->setNormalTexture(line.substr(startPos+1));
            
        }
    }
    mtlFile.close();

    std::ifstream objFile(std::string(RESOURCE_DIR) + "/models/" + fileName + ".obj", std::ios::ate | std::ios::binary);
    if(!objFile.is_open()) {
        throw std::runtime_error("RESOURCE LOADER ERROR: Could not read file: " + fileName + ".obj");
    }

    std::vector<glm::vec3> loadedPositions;
    std::vector<glm::vec3> loadedNormals;
    std::vector<glm::vec2> loadedTexCoords;
    size_t numVertsPerFace;
    uint32_t vertexOffset = 0;
    size_t indexStart, indexEnd;

    std::vector<std::shared_ptr<Mesh>> meshes;
    std::vector<std::string> matNames;

    objFile.seekg(0);
    while(std::getline(objFile, line)) {
        if(line.substr(0, 1) == "o" || line.length() == 0) {
            meshes.emplace_back(std::make_shared<Mesh>());
            vertexOffset = 0;

        } else if(line.substr(0, 6) == "usemtl") {
            matNames.emplace_back(line.substr(7));

        } else if(line.substr(0, 2) == "vn") {
            loadedNormals.emplace_back(ResourceLoader::textToVec3(line.substr(3)));
            
        } else if(line.substr(0, 2) == "vt") {
            loadedTexCoords.emplace_back(ResourceLoader::textToVec2(line.substr(3)));

        } else if(line.substr(0, 1) == "v") {
            loadedPositions.emplace_back(ResourceLoader::textToVec3(line.substr(2)));

        } else if(line.substr(0, 1) == "f") {
            numVertsPerFace = 0;
            startPos = 2;
            while(startPos >= 2 && startPos < line.length()) {
                endPos = line.find(' ', startPos);
                auto indices = line.substr(startPos, glm::min(endPos, line.length())-startPos);

                indexStart = 0;
                indexEnd = indices.find('/', indexStart);
                auto posIndex = static_cast<uint32_t>(std::stoul(indices.substr(indexStart, indexEnd-indexStart)) - 1);
                indexStart = indexEnd+1;
                indexEnd = indices.find('/', indexStart);
                auto texCoordIndex = static_cast<uint32_t>(std::stoul(indices.substr(indexStart, indexEnd-indexStart)) - 1);
                indexStart = indexEnd+1;
                auto normalIndex = static_cast<uint32_t>(std::stoul(indices.substr(indexStart, indices.length()-indexStart)) - 1);
                meshes.back()->addVertex(
                    loadedPositions[posIndex],
                    loadedNormals[normalIndex],
                    loadedTexCoords[texCoordIndex],
                    glm::vec3(0.0f)
                );

                numVertsPerFace++;
                startPos = endPos+1;
            }
            if(numVertsPerFace == 3) {
                meshes.back()->addIndex(vertexOffset);
                meshes.back()->addIndex(vertexOffset + 1);
                meshes.back()->addIndex(vertexOffset + 2);
            } else if(numVertsPerFace == 4) {
                meshes.back()->addIndex(vertexOffset);
                meshes.back()->addIndex(vertexOffset + 1);
                meshes.back()->addIndex(vertexOffset + 2);
                meshes.back()->addIndex(vertexOffset + 2);
                meshes.back()->addIndex(vertexOffset + 3);
                meshes.back()->addIndex(vertexOffset);
            }
            
            vertexOffset += numVertsPerFace;
        }
    }
    objFile.close();

    for(size_t m=0; m<meshes.size(); m++) {
        size_t matIndex = 0;
        while(matIndex < materials.size() && materials[matIndex]->getName() != matNames[m]) {
            matIndex++;
        }
        if(matIndex >= materials.size()) {
            throw std::runtime_error("RESOURCE LOADER ERROR: Could not assign a material to name " + matNames[m]);
        }

        if(materials[matIndex]->hasNormalTexture()) {
            meshes[m]->calculateTangents();
        }
        
        auto sceneNode = std::make_unique<SceneNode>(meshes[m], materials[matIndex]);
        parent->addChild(sceneNode);
    }
}

glm::vec2 ResourceLoader::textToVec2(std::string text) {
    size_t startPos = 0;
    size_t endPos = text.find(' ', startPos);
    float x = std::stof(text.substr(startPos, endPos-startPos));
    startPos = endPos+1;
    float y = std::stof(text.substr(startPos, text.length()-startPos));
    return glm::vec2(x, y);
}

glm::vec3 ResourceLoader::textToVec3(std::string text) {
    size_t startPos = 0;
    size_t endPos = text.find(' ', startPos);
    float x = std::stof(text.substr(startPos, endPos-startPos));
    startPos = endPos+1;
    endPos = text.find(' ', startPos);
    float y = std::stof(text.substr(startPos, endPos-startPos));
    startPos = endPos+1;
    float z = std::stof(text.substr(startPos, text.length()-startPos));
    return glm::vec3(x, y, z);
}