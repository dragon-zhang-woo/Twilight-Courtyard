#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class Shader;

static constexpr int MAX_BONES = 128;
static constexpr int MAX_BONE_INFLUENCE = 4;

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 texCoord{0.0f};
    glm::vec3 tangent{1.0f, 0.0f, 0.0f};
    int boneIds[MAX_BONE_INFLUENCE] = {-1, -1, -1, -1};
    float weights[MAX_BONE_INFLUENCE] = {0.0f, 0.0f, 0.0f, 0.0f};
};

struct MaterialPBR {
    GLuint albedoMap = 0;
    GLuint normalMap = 0;
    GLuint ormMap = 0;       // R=AO, G=Roughness, B=Metallic
    GLuint emissiveMap = 0;
    int alphaMode = 0; // glTF OPAQUE, MASK, BLEND (cutout fallback)
    float alphaCutoff = 0.5f;
    float baseAlpha = 1.0f;
    bool doubleSided = false;
    bool cullBackFaces = false; // legacy OBJ geometry may be open on one side
    bool hasNormalMap = false;
    bool hasOrmMap = false;
    bool hasEmissiveMap = false;

    glm::vec3 baseColor{1.0f};
    glm::vec3 emissive{0.0f};
    float roughness = 0.5f;
    float metallic = 0.0f;
};

struct Mesh {
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
    MaterialPBR material;
    glm::mat4 nodeTransform{1.0f};
    bool isSkinned = false;

    void draw(const Shader& shader, const glm::mat4& modelMatrix, bool bindMaterials) const;
};

struct BoneInfo {
    int id = -1;
    glm::mat4 offset{1.0f};
};

struct KeyVec3 {
    glm::vec3 value{0.0f};
    float time = 0.0f;
};

struct KeyQuat {
    glm::quat value{1.0f, 0.0f, 0.0f, 0.0f};
    float time = 0.0f;
};

struct BoneTRS {
    glm::vec3 pos{0.0f};
    glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
};

struct BoneChannel {
    std::string name;
    std::vector<KeyVec3> positions;
    std::vector<KeyQuat> rotations;
    std::vector<KeyVec3> scales;

    BoneTRS evaluateTRS(float animTime) const;
    glm::mat4 evaluate(float animTime) const;
};

struct AnimNode {
    std::string name;
    glm::mat4 transform{1.0f};
    std::vector<AnimNode> children;
};

struct AnimationClip {
    std::string name;
    float duration = 0.0f;
    float ticksPerSecond = 25.0f;
    std::unordered_map<std::string, BoneChannel> channels;
};

class Model {
    void releaseMeshes();
public:
    Model() = default;
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    ~Model() { releaseMeshes(); }
    using Marker = std::pair<std::string, glm::mat4>;
    std::vector<Marker> markers;
    std::vector<Marker> markersWithPrefix(const std::string& prefix) const;
    std::vector<Mesh> meshes;
    std::unordered_map<std::string, BoneInfo> boneInfoMap;
    std::vector<AnimationClip> clips;
    AnimNode rootNode;
    glm::mat4 globalInverseTransform{1.0f};
    bool hasSkeleton = false;

    glm::vec3 boundsMin{1e9f};
    glm::vec3 boundsMax{-1e9f};

    bool load(const std::string& path);
    void draw(const Shader& shader, const glm::mat4& modelMatrix, bool bindMaterials = true) const;

    // Convenience transform that scales the model to targetHeight meters and places its bottom at Y=0 centered in XZ.
    glm::mat4 normalizedGroundMatrix(float targetHeight) const;
};

class Animator {
public:
    Animator() { finalBoneMatrices.fill(glm::mat4(1.0f)); }

    void bind(const Model* m);
    void playClip(int clipIndex, bool resetTime = false);
    void crossfadeTo(int clipIndex, float duration = 0.30f);
    void update(float dt);

    const std::array<glm::mat4, MAX_BONES>& boneMatrices() const { return finalBoneMatrices; }
    int currentClip() const { return activeClip; }
    int clipCount() const { return model ? (int)model->clips.size() : 0; }
    std::string clipName(int i) const;

    int boneCount() const { return model ? int(model->boneInfoMap.size()) : 0; }
    float timeSeconds() const;
    float durationSeconds() const;
    void seekSeconds(float seconds);
    int sourceClip() const { return prevClip; }
    float blendWeight() const;

    float speed = 1.0f;
    bool paused = false;

private:
    const Model* model = nullptr;
    int activeClip = 0;
    float currentTime = 0.0f;
    int prevClip = -1;
    float prevTime = 0.0f;
    float blendElapsed = 0.0f;
    float blendDuration = 0.0f;
    std::array<glm::mat4, MAX_BONES> finalBoneMatrices;

    void calculateBoneTransform(const AnimNode& node, const glm::mat4& parentTransform);
};
