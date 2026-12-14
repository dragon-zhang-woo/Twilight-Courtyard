#include "scene/Model.h"
#include "core/Shader.h"
#include "resource/Texture.h"

#include <assimp/Importer.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace {

glm::mat4 toGlm(const aiMatrix4x4& m) {
    glm::mat4 r;
    r[0][0] = m.a1; r[1][0] = m.a2; r[2][0] = m.a3; r[3][0] = m.a4;
    r[0][1] = m.b1; r[1][1] = m.b2; r[2][1] = m.b3; r[3][1] = m.b4;
    r[0][2] = m.c1; r[1][2] = m.c2; r[2][2] = m.c3; r[3][2] = m.c4;
    r[0][3] = m.d1; r[1][3] = m.d2; r[2][3] = m.d3; r[3][3] = m.d4;
    return r;
}

glm::vec3 toGlm(const aiVector3D& v) { return {v.x, v.y, v.z}; }
glm::quat toGlm(const aiQuaternion& q) { return {q.w, q.x, q.y, q.z}; }

glm::vec3 srgbToLinear(const glm::vec3& c) {
    return glm::vec3(std::pow(std::max(c.r, 0.0f), 2.2f),
                     std::pow(std::max(c.g, 0.0f), 2.2f),
                     std::pow(std::max(c.b, 0.0f), 2.2f));
}

GLuint loadMaterialTexture(const aiScene* scene, const aiMaterial* mat, aiTextureType type,
                           const std::string& modelDir, const std::string& modelPath, bool srgb) {
    if (mat->GetTextureCount(type) == 0) return 0;
    aiString texPath;
    if (mat->GetTexture(type, 0, &texPath) != AI_SUCCESS) return 0;

    std::string raw = texPath.C_Str();
    if (const aiTexture* embedded = scene->GetEmbeddedTexture(raw.c_str())) {
        std::string key = modelPath + "::" + raw;
        if (embedded->mHeight == 0) {
            return TextureLoader::loadFromMemory(
                reinterpret_cast<const unsigned char*>(embedded->pcData),
                static_cast<int>(embedded->mWidth), key, srgb);
        } else {
            return TextureLoader::loadFromRGBA(
                reinterpret_cast<const unsigned char*>(embedded->pcData),
                static_cast<int>(embedded->mWidth), static_cast<int>(embedded->mHeight), srgb);
        }
    }

    std::filesystem::path full = std::filesystem::path(modelDir) / raw;
    return TextureLoader::load2D(full.lexically_normal().string(), srgb);
}

void copyNodeHierarchy(const aiNode* src, AnimNode& dst) {
    dst.name = src->mName.C_Str();
    dst.transform = toGlm(src->mTransformation);
    dst.children.resize(src->mNumChildren);
    for (unsigned i = 0; i < src->mNumChildren; ++i) {
        copyNodeHierarchy(src->mChildren[i], dst.children[i]);
    }
}

}  // namespace

void Mesh::draw(const Shader& shader, const glm::mat4& modelMatrix, bool bindMaterials) const {
    glm::mat4 world = isSkinned ? modelMatrix : (modelMatrix * nodeTransform);
    shader.setMat4("uModel", world);

    // Keep shadow silhouettes identical even when full PBR bindings are skipped.
    const bool masked = material.alphaMode != 0;
    shader.setInt("uAlphaMask", masked);
    if (masked) {
        shader.setFloat("uAlphaCutoff", material.alphaCutoff);
        shader.setFloat("uBaseAlpha", material.baseAlpha);
    }
    if (bindMaterials || masked) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, material.albedoMap ? material.albedoMap : TextureLoader::defaultWhite());
    }
    if (bindMaterials) {
        shader.setInt("uDoubleSided", material.doubleSided);
        shader.setVec3("uBaseColor", material.baseColor);
        shader.setVec3("uEmissiveColor", material.emissive);
        shader.setFloat("uRoughness", material.roughness);
        shader.setFloat("uMetallic", material.metallic);
        shader.setInt("uHasNormalMap", material.hasNormalMap ? 1 : 0);
        shader.setInt("uHasOrmMap", material.hasOrmMap ? 1 : 0);
        shader.setInt("uHasEmissiveMap", material.hasEmissiveMap ? 1 : 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, material.normalMap ? material.normalMap : TextureLoader::defaultNormal());
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, material.ormMap ? material.ormMap : TextureLoader::defaultORM());
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, material.emissiveMap ? material.emissiveMap : TextureLoader::defaultBlack());
    }

    if (material.cullBackFaces) {
        glEnable(GL_CULL_FACE);
        if (glm::determinant(glm::mat3(world)) < 0) glFrontFace(GL_CW);
    } else glDisable(GL_CULL_FACE);
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
    if (material.cullBackFaces) {
        glFrontFace(GL_CCW);
        glDisable(GL_CULL_FACE);
    }
}

std::vector<Model::Marker> Model::markersWithPrefix(const std::string& prefix) const {
    std::vector<Marker> matches;
    for (const auto& m : markers)
        if (m.first.rfind(prefix, 0) == 0) matches.push_back(m);
    std::sort(matches.begin(), matches.end(), [](const Marker& a, const Marker& b) {
        return a.first < b.first;
    });
    return matches;
}

bool Model::load(const std::string& path) {
    std::filesystem::path fsPath(path);
    std::string ext = fsPath.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    const bool isGltf = (ext == ".gltf" || ext == ".glb");
    const std::string modelDir = fsPath.parent_path().string();

    unsigned flags = aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_CalcTangentSpace |
                     aiProcess_LimitBoneWeights | aiProcess_FlipUVs;
    if (!isGltf) flags |= aiProcess_JoinIdenticalVertices;

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(path, flags);
    if (!scene || !scene->mRootNode || ((scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) && scene->mNumMeshes != 0)) {
        std::cerr << "[Model] Assimp failed on " << path << ": " << importer.GetErrorString() << "\n";
        return false;
    }

    releaseMeshes();
    markers.clear();
    boneInfoMap.clear();
    clips.clear();
    boundsMin = glm::vec3(1e9f);
    boundsMax = glm::vec3(-1e9f);
    hasSkeleton = false;

    copyNodeHierarchy(scene->mRootNode, rootNode);
    globalInverseTransform = glm::inverse(toGlm(scene->mRootNode->mTransformation));

    auto processMesh = [&](const aiMesh* am, const glm::mat4& nodeXform) {
        std::vector<Vertex> verts(am->mNumVertices);
        const bool skinned = am->HasBones();
        if (skinned) hasSkeleton = true;

        for (unsigned i = 0; i < am->mNumVertices; ++i) {
            Vertex& v = verts[i];
            v.position = toGlm(am->mVertices[i]);
            if (am->HasNormals()) v.normal = toGlm(am->mNormals[i]);
            if (am->mTextureCoords[0]) {
                v.texCoord = glm::vec2(am->mTextureCoords[0][i].x, am->mTextureCoords[0][i].y);
            }
            if (am->HasTangentsAndBitangents()) {
                v.tangent = toGlm(am->mTangents[i]);
            }

            // Track model bounds in scene space (apply nodeXform)
            glm::vec3 wp = glm::vec3(nodeXform * glm::vec4(v.position, 1.0f));
            boundsMin = glm::min(boundsMin, wp);
            boundsMax = glm::max(boundsMax, wp);
        }

        // Extract bone weights
        for (unsigned b = 0; b < am->mNumBones; ++b) {
            const aiBone* bone = am->mBones[b];
            std::string bName = bone->mName.C_Str();
            int boneId = -1;
            if (auto it = boneInfoMap.find(bName); it == boneInfoMap.end()) {
                boneId = (int)boneInfoMap.size();
                if (boneId < MAX_BONES) {
                    boneInfoMap[bName] = {boneId, toGlm(bone->mOffsetMatrix)};
                } else {
                    continue;
                }
            } else {
                boneId = it->second.id;
            }
            for (unsigned w = 0; w < bone->mNumWeights; ++w) {
                unsigned vid = bone->mWeights[w].mVertexId;
                float weight = bone->mWeights[w].mWeight;
                if (vid >= verts.size() || weight <= 0.0f) continue;
                for (int slot = 0; slot < MAX_BONE_INFLUENCE; ++slot) {
                    if (verts[vid].boneIds[slot] < 0) {
                        verts[vid].boneIds[slot] = boneId;
                        verts[vid].weights[slot] = weight;
                        break;
                    }
                }
            }
        }
        // Normalize bone weights
        if (skinned) {
            for (auto& v : verts) {
                float sum = v.weights[0] + v.weights[1] + v.weights[2] + v.weights[3];
                if (sum > 1e-5f) {
                    for (int s = 0; s < MAX_BONE_INFLUENCE; ++s) v.weights[s] /= sum;
                } else {
                    v.boneIds[0] = 0;
                    v.weights[0] = 1.0f;
                }
            }
        }

        std::vector<unsigned> indices;
        indices.reserve(am->mNumFaces * 3);
        for (unsigned f = 0; f < am->mNumFaces; ++f) {
            const aiFace& face = am->mFaces[f];
            for (unsigned k = 0; k < face.mNumIndices; ++k) indices.push_back(face.mIndices[k]);
        }

        MaterialPBR matPbr;
        if (am->mMaterialIndex < scene->mNumMaterials) {
            const aiMaterial* mat = scene->mMaterials[am->mMaterialIndex];
            // Albedo
            matPbr.albedoMap = loadMaterialTexture(scene, mat, aiTextureType_BASE_COLOR, modelDir, path, true);
            if (!matPbr.albedoMap)
                matPbr.albedoMap = loadMaterialTexture(scene, mat, aiTextureType_DIFFUSE, modelDir, path, true);

            aiColor4D baseCol(1, 1, 1, 1);
            if (mat->Get(AI_MATKEY_BASE_COLOR, baseCol) == AI_SUCCESS) {
                matPbr.baseColor = isGltf ? glm::vec3(baseCol.r, baseCol.g, baseCol.b)
                                          : srgbToLinear({baseCol.r, baseCol.g, baseCol.b});
            } else if (mat->Get(AI_MATKEY_COLOR_DIFFUSE, baseCol) == AI_SUCCESS) {
                matPbr.baseColor = isGltf ? glm::vec3(baseCol.r, baseCol.g, baseCol.b)
                                          : srgbToLinear({baseCol.r, baseCol.g, baseCol.b});
            }

            aiString mode;
            int twoSided = 0;
            mat->Get(AI_MATKEY_TWOSIDED, twoSided);
            matPbr.doubleSided = twoSided != 0;
            matPbr.cullBackFaces = isGltf && !matPbr.doubleSided;
            if (isGltf) {
                matPbr.baseAlpha = baseCol.a;
                mat->Get(AI_MATKEY_GLTF_ALPHAMODE, mode);
                mat->Get(AI_MATKEY_GLTF_ALPHACUTOFF, matPbr.alphaCutoff);
                const std::string type(mode.C_Str());
                matPbr.alphaMode = type == "MASK" ? 1 : type == "BLEND" ? 2 : 0;
            }

            // Normal map
            matPbr.normalMap = loadMaterialTexture(scene, mat, aiTextureType_NORMALS, modelDir, path, false);
            if (!matPbr.normalMap)
                matPbr.normalMap = loadMaterialTexture(scene, mat, aiTextureType_HEIGHT, modelDir, path, false);
            matPbr.hasNormalMap = (matPbr.normalMap != 0);

            // ORM (AO / Roughness / Metallic)
            matPbr.ormMap = loadMaterialTexture(scene, mat, aiTextureType_DIFFUSE_ROUGHNESS, modelDir, path, false);
            if (!matPbr.ormMap)
                matPbr.ormMap = loadMaterialTexture(scene, mat, aiTextureType_METALNESS, modelDir, path, false);
            if (!matPbr.ormMap)
                matPbr.ormMap = loadMaterialTexture(scene, mat, aiTextureType_UNKNOWN, modelDir, path, false);
            matPbr.hasOrmMap = (matPbr.ormMap != 0);

            float rough = 0.5f, metal = 0.0f;
            if (mat->Get(AI_MATKEY_ROUGHNESS_FACTOR, rough) == AI_SUCCESS) {
                matPbr.roughness = rough;
            } else {
                float shininess = 32.0f;
                if (mat->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS) {
                    matPbr.roughness = std::clamp(1.0f - shininess / 200.0f, 0.12f, 0.92f);
                }
            }
            if (mat->Get(AI_MATKEY_METALLIC_FACTOR, metal) == AI_SUCCESS) {
                matPbr.metallic = metal;
            }
            // Our procedural OBJ materials bake exact AO/Roughness/Metallic into *_orm.png
            if (!isGltf && matPbr.hasOrmMap) {
                matPbr.roughness = 1.0f;
                matPbr.metallic = 1.0f;
            }

            // Emissive
            matPbr.emissiveMap = loadMaterialTexture(scene, mat, aiTextureType_EMISSIVE, modelDir, path, true);
            matPbr.hasEmissiveMap = (matPbr.emissiveMap != 0);
            aiColor3D em(0, 0, 0);
            if (mat->Get(AI_MATKEY_COLOR_EMISSIVE, em) == AI_SUCCESS) {
                matPbr.emissive = {em.r, em.g, em.b};
            }
        }

        Mesh out;
        out.material = matPbr;
        out.nodeTransform = nodeXform;
        out.isSkinned = skinned;
        out.indexCount = (GLsizei)indices.size();

        glGenVertexArrays(1, &out.vao);
        glGenBuffers(1, &out.vbo);
        glGenBuffers(1, &out.ebo);
        glBindVertexArray(out.vao);
        glBindBuffer(GL_ARRAY_BUFFER, out.vbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, out.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned), indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
        glEnableVertexAttribArray(4);
        glVertexAttribIPointer(4, 4, GL_INT, sizeof(Vertex), (void*)offsetof(Vertex, boneIds));
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, weights));
        glBindVertexArray(0);

        meshes.push_back(out);
    };

    auto traverse = [&](auto& self, const aiNode* node, const glm::mat4& parentXform) -> void {
        glm::mat4 cur = parentXform * toGlm(node->mTransformation);
        // Match static meshes in model space, including the root transform exactly once.
        const std::string nodeName = node->mName.C_Str();
        for (auto prefix : {"LIGHT_", "PATH_", "STOP_", "CAM_", "EMBER_", "PROP_"}) {
            if (nodeName.rfind(prefix, 0) == 0) {
                markers.emplace_back(nodeName, cur);
                break;
            }
        }
        for (unsigned i = 0; i < node->mNumMeshes; ++i) {
            processMesh(scene->mMeshes[node->mMeshes[i]], cur);
        }
        for (unsigned i = 0; i < node->mNumChildren; ++i) {
            self(self, node->mChildren[i], cur);
        }
    };
    traverse(traverse, scene->mRootNode, glm::mat4(1.0f));

    if (meshes.empty()) {
        boundsMin = boundsMax = glm::vec3(0);
        for (const auto& m : markers) {
            const auto& p = m.second[3];
            std::cout << "[Marker] " << m.first << " " << p.x << " " << p.y << " " << p.z << "\n";
        }
        return !markers.empty();
    }

    // Extract skeletal animation clips
    for (unsigned a = 0; a < scene->mNumAnimations; ++a) {
        const aiAnimation* anim = scene->mAnimations[a];
        AnimationClip clip;
        clip.name = anim->mName.length > 0 ? anim->mName.C_Str() : ("Clip_" + std::to_string(a));
        clip.duration = (float)anim->mDuration;
        clip.ticksPerSecond = anim->mTicksPerSecond > 0.0 ? (float)anim->mTicksPerSecond : 25.0f;

        for (unsigned c = 0; c < anim->mNumChannels; ++c) {
            const aiNodeAnim* ch = anim->mChannels[c];
            BoneChannel bc;
            bc.name = ch->mNodeName.C_Str();
            bc.positions.reserve(ch->mNumPositionKeys);
            for (unsigned k = 0; k < ch->mNumPositionKeys; ++k)
                bc.positions.push_back({toGlm(ch->mPositionKeys[k].mValue), (float)ch->mPositionKeys[k].mTime});
            bc.rotations.reserve(ch->mNumRotationKeys);
            for (unsigned k = 0; k < ch->mNumRotationKeys; ++k)
                bc.rotations.push_back({glm::normalize(toGlm(ch->mRotationKeys[k].mValue)), (float)ch->mRotationKeys[k].mTime});
            bc.scales.reserve(ch->mNumScalingKeys);
            for (unsigned k = 0; k < ch->mNumScalingKeys; ++k)
                bc.scales.push_back({toGlm(ch->mScalingKeys[k].mValue), (float)ch->mScalingKeys[k].mTime});
            clip.channels[bc.name] = std::move(bc);
        }
        clips.push_back(std::move(clip));
    }

    size_t totalTris = 0;
    for (const auto& m : meshes) totalTris += (size_t)m.indexCount / 3;
    std::cout << "[Model] Loaded " << fsPath.filename().string() << ": " << meshes.size() << " meshes, "
              << totalTris << " tris, " << boneInfoMap.size() << " bones, " << clips.size() << " clips, bounds=("
              << boundsMin.x << "," << boundsMin.y << "," << boundsMin.z << ")..("
              << boundsMax.x << "," << boundsMax.y << "," << boundsMax.z << ")\n";
    return true;
}

void Model::draw(const Shader& shader, const glm::mat4& modelMatrix, bool bindMaterials) const {
    for (const auto& m : meshes) m.draw(shader, modelMatrix, bindMaterials);
}

glm::mat4 Model::normalizedGroundMatrix(float targetHeight) const {
    glm::vec3 ext = boundsMax - boundsMin;
    float h = std::max(ext.y, 1e-4f);
    float s = targetHeight / h;
    glm::vec3 centerXZ(0.5f * (boundsMin.x + boundsMax.x), boundsMin.y, 0.5f * (boundsMin.z + boundsMax.z));
    glm::mat4 m(1.0f);
    m = glm::scale(m, glm::vec3(s));
    m = glm::translate(m, -centerXZ);
    return m;
}

// ---------------- BoneChannel & Animator ----------------

namespace {
template <typename KeyT>
int findKeyIndex(const std::vector<KeyT>& keys, float t) {
    for (int i = 0; i + 1 < (int)keys.size(); ++i) {
        if (t < keys[i + 1].time) return i;
    }
    return std::max(0, (int)keys.size() - 2);
}

float interpFactor(float t0, float t1, float t) {
    float diff = t1 - t0;
    return diff > 1e-6f ? std::clamp((t - t0) / diff, 0.0f, 1.0f) : 0.0f;
}
}  // namespace

BoneTRS BoneChannel::evaluateTRS(float t) const {
    BoneTRS out;
    if (positions.size() == 1) {
        out.pos = positions[0].value;
    } else if (positions.size() > 1) {
        int i = findKeyIndex(positions, t);
        float f = interpFactor(positions[i].time, positions[i + 1].time, t);
        out.pos = glm::mix(positions[i].value, positions[i + 1].value, f);
    }

    if (rotations.size() == 1) {
        out.rot = rotations[0].value;
    } else if (rotations.size() > 1) {
        int i = findKeyIndex(rotations, t);
        float f = interpFactor(rotations[i].time, rotations[i + 1].time, t);
        out.rot = glm::normalize(glm::slerp(rotations[i].value, rotations[i + 1].value, f));
    }

    if (scales.size() == 1) {
        out.scale = scales[0].value;
    } else if (scales.size() > 1) {
        int i = findKeyIndex(scales, t);
        float f = interpFactor(scales[i].time, scales[i + 1].time, t);
        out.scale = glm::mix(scales[i].value, scales[i + 1].value, f);
    }
    return out;
}

glm::mat4 BoneChannel::evaluate(float t) const {
    BoneTRS trs = evaluateTRS(t);
    return glm::translate(glm::mat4(1.0f), trs.pos) * glm::toMat4(trs.rot) * glm::scale(glm::mat4(1.0f), trs.scale);
}

void Animator::bind(const Model* m) {
    model = m;
    activeClip = 0;
    currentTime = 0.0f;
    prevClip = -1;
    prevTime = 0.0f;
    blendElapsed = 0.0f;
    blendDuration = 0.0f;
    finalBoneMatrices.fill(glm::mat4(1.0f));
    if (model && !model->clips.empty()) {
        calculateBoneTransform(model->rootNode, glm::mat4(1.0f));
    }
}

void Animator::playClip(int clipIndex, bool resetTime) {
    if (!model || model->clips.empty()) return;
    int clamped = std::clamp(clipIndex, 0, (int)model->clips.size() - 1);
    if (clamped != activeClip || resetTime) {
        activeClip = clamped;
        currentTime = 0.0f;
        prevClip = -1;
        blendDuration = 0.0f;
    }
}

void Animator::crossfadeTo(int clipIndex, float duration) {
    if (!model || model->clips.empty()) return;
    int clamped = std::clamp(clipIndex, 0, (int)model->clips.size() - 1);
    if (clamped == activeClip) return;
    if (duration <= 1e-3f) {
        playClip(clamped, true);
        return;
    }
    prevClip = activeClip;
    prevTime = currentTime;
    activeClip = clamped;
    currentTime = 0.0f;
    blendElapsed = 0.0f;
    blendDuration = duration;
}

std::string Animator::clipName(int i) const {
    if (!model || i < 0 || i >= (int)model->clips.size()) return "";
    return model->clips[i].name;
}

float Animator::timeSeconds() const {
    return clipCount() ? currentTime / model->clips[activeClip].ticksPerSecond : 0.f;
}

float Animator::durationSeconds() const {
    if (!clipCount()) return 0.f;
    const auto& clip = model->clips[activeClip];
    return clip.duration / clip.ticksPerSecond;
}

void Animator::seekSeconds(float seconds) {
    if (!clipCount()) return;
    const auto& clip = model->clips[activeClip];
    currentTime = std::clamp(seconds * clip.ticksPerSecond, 0.f, clip.duration);
    prevClip = -1;
    blendDuration = blendElapsed = 0.f;
    calculateBoneTransform(model->rootNode, glm::mat4(1.f));
}

float Animator::blendWeight() const {
    if (prevClip < 0 || blendDuration <= 0.f) return 1.f;
    const float t = std::clamp(blendElapsed / blendDuration, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void Animator::update(float dt) {
    if (!model || model->clips.empty()) return;
    const AnimationClip& clip = model->clips[activeClip];
    if (!paused && clip.duration > 1e-4f) {
        currentTime = std::fmod(currentTime + dt * clip.ticksPerSecond * speed, clip.duration);
        if (currentTime < 0.0f) currentTime += clip.duration;
    }
    if (prevClip >= 0 && blendDuration > 1e-4f) {
        const AnimationClip& oldClip = model->clips[prevClip];
        if (!paused && oldClip.duration > 1e-4f) {
            prevTime = std::fmod(prevTime + dt * oldClip.ticksPerSecond * speed, oldClip.duration);
            if (prevTime < 0.0f) prevTime += oldClip.duration;
        }
        if (!paused) blendElapsed += dt;
        if (blendElapsed >= blendDuration) {
            prevClip = -1;
            blendDuration = 0.0f;
        }
    }
    calculateBoneTransform(model->rootNode, glm::mat4(1.0f));
}

void Animator::calculateBoneTransform(const AnimNode& node, const glm::mat4& parentTransform) {
    const AnimationClip& clip = model->clips[activeClip];
    glm::mat4 localTransform = node.transform;
    const bool blending = (prevClip >= 0 && blendDuration > 1e-4f);
    if (blending) {
        const AnimationClip& oldClip = model->clips[prevClip];
        auto itA = oldClip.channels.find(node.name);
        auto itB = clip.channels.find(node.name);
        if (itA != oldClip.channels.end() && itB != clip.channels.end()) {
            const float w = blendWeight();
            BoneTRS a = itA->second.evaluateTRS(prevTime);
            BoneTRS b = itB->second.evaluateTRS(currentTime);
            glm::vec3 pos = glm::mix(a.pos, b.pos, w);
            glm::quat rot = glm::normalize(glm::slerp(a.rot, b.rot, w));
            glm::vec3 scl = glm::mix(a.scale, b.scale, w);
            localTransform = glm::translate(glm::mat4(1.0f), pos) * glm::toMat4(rot) * glm::scale(glm::mat4(1.0f), scl);
        } else if (itB != clip.channels.end()) {
            localTransform = itB->second.evaluate(currentTime);
        } else if (itA != oldClip.channels.end()) {
            localTransform = itA->second.evaluate(prevTime);
        }
    } else if (auto it = clip.channels.find(node.name); it != clip.channels.end()) {
        localTransform = it->second.evaluate(currentTime);
    }
    glm::mat4 globalTransform = parentTransform * localTransform;

    if (auto bit = model->boneInfoMap.find(node.name); bit != model->boneInfoMap.end()) {
        int idx = bit->second.id;
        if (idx >= 0 && idx < MAX_BONES) {
            finalBoneMatrices[idx] = globalTransform * bit->second.offset;
        }
    }
    for (const auto& child : node.children) {
        calculateBoneTransform(child, globalTransform);
    }
}

void Model::releaseMeshes() {
    for (const auto& mesh : meshes) {
        glDeleteVertexArrays(1, &mesh.vao);
        glDeleteBuffers(1, &mesh.vbo);
        glDeleteBuffers(1, &mesh.ebo);
    }
    meshes.clear();
}
