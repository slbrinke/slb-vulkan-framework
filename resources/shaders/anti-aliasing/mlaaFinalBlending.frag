#version 450

layout(location = 0) in vec2 passTexCoord;

#include Camera
#include Renderer

layout(set = 1, binding = 0) uniform sampler2D shadingResult;
layout(set = 1, binding = 1) uniform sampler2D blendWeights;

layout(location = 0) out vec4 fragmentColor;

vec3 convertSRGBToLinear(vec3 srgb) {
    vec3 linear = vec3(0.0, 0.0, 0.0);
    if(srgb.x <= 0.04045) {
        linear.x = srgb.x / 12.92;
    } else {
        linear.x = pow((srgb.x + 0.055) / 1.055, 2.4);
    }
    if(srgb.y <= 0.04045) {
        linear.y = srgb.y / 12.92;
    } else {
        linear.y = pow((srgb.y + 0.055) / 1.055, 2.4);
    }
    if(srgb.z <= 0.04045) {
        linear.z = srgb.z / 12.92;
    } else {
        linear.z = pow((srgb.z + 0.055) / 1.055, 2.4);
    }
    return linear;
}

void main() {
    vec3 final = vec3(0.0, 0.0, 0.0);

    vec2 screenCoord = vec2(
        (floor(gl_FragCoord.x) + 0.5f) / camera.screenWidth,
        (floor(gl_FragCoord.y) + 0.5f) / camera.screenHeight
    );
    vec4 northWest = texture(blendWeights, screenCoord);
    float east = texture(blendWeights, screenCoord + vec2(1.0f / camera.screenWidth, 0.0f)).y;
    float south = texture(blendWeights, screenCoord + vec2(0.0f, 1.0f / camera.screenHeight)).w;
    vec4 weights = vec4(northWest.x, east, northWest.z, south);
    float weightSum = dot(weights, vec4(1.0f));

    if(weightSum > 0.0f) {
        final += weights.x * vec3(texture(shadingResult, screenCoord + vec2(0.0f, -weights.x / camera.screenHeight)));
        final += weights.y * vec3(texture(shadingResult, screenCoord + vec2(0.0f, weights.y / camera.screenHeight)));
        final += weights.z * vec3(texture(shadingResult, screenCoord + vec2(-weights.z / camera.screenWidth, 0.0f)));
        final += weights.w * vec3(texture(shadingResult, screenCoord + vec2(weights.w / camera.screenWidth, 0.0f)));
        final /= weightSum;

    } else {
        final = vec3(texture(shadingResult, screenCoord));
    }

    fragmentColor = vec4(final, 1.0);

}