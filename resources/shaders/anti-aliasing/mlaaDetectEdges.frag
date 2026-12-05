#version 450

layout(location = 0) in vec2 passTexCoord;

#include Camera
#include Renderer

layout(set = 1, binding = 0) uniform sampler2D shadingResult;

layout(location = 0) out vec4 fragmentColor;

void main() {
    vec4 currentPixelColor = texture(shadingResult, passTexCoord);
    vec4 leftPixelColor = texture(shadingResult, vec2(
        clamp(passTexCoord.x - (1.0f / camera.screenWidth), 0.0f, 1.0f),
        passTexCoord.y
    ));
    vec4 topPixelColor = texture(shadingResult, vec2(
        passTexCoord.x,
        clamp(passTexCoord.y - (1.0f / camera.screenHeight), 0.0f, 1.0f)
    ));

    float currentLuminance = 0.2126f * currentPixelColor.r + 0.7152f * currentPixelColor.g + 0.0722f * currentPixelColor.b;
    float leftLuminance = 0.2126f * leftPixelColor.r + 0.7152f * leftPixelColor.g + 0.0722f * leftPixelColor.b;
    float topLuminance = 0.2126f * topPixelColor.r + 0.7152f * topPixelColor.g + 0.0722f * topPixelColor.b;

    float leftEdge = 0.0f;
    float topEdge = 0.0f;
    float threshold = 0.1f;
    if(abs(leftLuminance - currentLuminance) > threshold) {
        leftEdge = 1.0f;
    }
    if(abs(topLuminance - currentLuminance) > threshold) {
        topEdge = 1.0f;
    }

    fragmentColor = vec4(leftEdge, topEdge, 0.0, 1.0);

}