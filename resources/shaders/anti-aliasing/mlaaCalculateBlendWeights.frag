#version 450

layout(location = 0) in vec2 passTexCoord;

#include Camera
#include Renderer

layout(set = 0, binding = 3) uniform sampler2D areaTexture;
layout(set = 1, binding = 0) uniform sampler2D edgelTexture;

layout(location = 0) out vec4 fragmentColor;

float findLeftEdgeEnd(vec2 screenCoord, int maxSearchSteps) {
    vec2 searchCoord = screenCoord - vec2(1.5f / camera.screenWidth, 0.0f);
    float edgelNorthEdge = textureLod(edgelTexture, searchCoord, 0.0f).y;
    int dist = 0;
    while(dist < maxSearchSteps && edgelNorthEdge >= 0.9f) {
        dist++;
        searchCoord -= vec2(2.0f / camera.screenWidth, 0.0f);
        // have to use textureLod because of varying control flow
        edgelNorthEdge = textureLod(edgelTexture, searchCoord, 0.0f).y;
    }
    return - min(2.0f * float(dist) + 2.0f * edgelNorthEdge, 2.0f * float(maxSearchSteps));
}

float findRightEdgeEnd(vec2 screenCoord, int maxSearchSteps) {
    vec2 searchCoord = screenCoord + vec2(1.5f / camera.screenWidth, 0.0f);
    float edgelNorthEdge = textureLod(edgelTexture, searchCoord, 0.0f).y;
    int dist = 0;
    while(dist < maxSearchSteps && edgelNorthEdge >= 0.9f) {
        dist++;
        searchCoord += vec2(2.0f / camera.screenWidth, 0.0f);
        edgelNorthEdge = textureLod(edgelTexture, searchCoord, 0.0f).y;
    }
    return min(2.0f * float(dist) + 2.0f * edgelNorthEdge, 2.0f * float(maxSearchSteps));
}

float findTopEdgeEnd(vec2 screenCoord, int maxSearchSteps) {
    vec2 searchCoord = screenCoord - vec2(0.0f, 1.5f / camera.screenHeight);
    float edgelWestEdge = textureLod(edgelTexture, searchCoord, 0.0f).x;
    int dist = 0;
    while(dist < maxSearchSteps && edgelWestEdge >= 0.9f) {
        dist++;
        searchCoord -= vec2(0.0f, 2.0f / camera.screenHeight);
        edgelWestEdge = textureLod(edgelTexture, searchCoord, 0.0f).x;
    }
    return - min(2.0f * float(dist) + 2.0f * edgelWestEdge, 2.0f * float(maxSearchSteps));
}

float findBottomEdgeEnd(vec2 screenCoord, int maxSearchSteps) {
    vec2 searchCoord = screenCoord + vec2(0.0f, 1.5f / camera.screenHeight);
    float edgelWestEdge = textureLod(edgelTexture, searchCoord, 0.0f).x;
    int dist = 0;
    while(dist < maxSearchSteps && edgelWestEdge >= 0.9f) {
        dist++;
        searchCoord += vec2(0.0f, 2.0f / camera.screenHeight);
        edgelWestEdge = textureLod(edgelTexture, searchCoord, 0.0f).x;
    }
    return min(2.0f * float(dist) + 2.0f * edgelWestEdge, 2.0f * float(maxSearchSteps));
}

void main() {
    // find distance to ends of the current edge
    int maxSearchSteps = 3;
    vec4 currentEdgel = texture(edgelTexture, passTexCoord);

    vec4 blendWeights = vec4(0.0f);

    vec2 screenCoord = vec2(
        (floor(gl_FragCoord.x) + 0.5f) / camera.screenWidth,
        (floor(gl_FragCoord.y) + 0.5f) / camera.screenHeight
    );

    if(currentEdgel.y > 0.5f) {
        vec2 edgeDist = vec2(
            findLeftEdgeEnd(screenCoord, maxSearchSteps),
            findRightEdgeEnd(screenCoord, maxSearchSteps)
        );
        float crossEdgeLeft = textureLod(edgelTexture, screenCoord + vec2(edgeDist.x / camera.screenWidth, -0.25f / camera.screenHeight), 0.0f).x;
        float crossEdgeRight = textureLod(edgelTexture, screenCoord + vec2((edgeDist.y + 1.0f) / camera.screenWidth, -0.25f / camera.screenHeight), 0.0f).x;
        
        vec2 areaTexCoord = vec2(
            (32.0f * round(4.0f * crossEdgeLeft) + abs(edgeDist.x)) / (32.0f * 5.0f - 1.0f),
            1.0f - (32.0f * round(4.0f * crossEdgeRight) + abs(edgeDist.y)) / (32.0f * 5.0f - 1.0f)
        );
        blendWeights.xy = textureLod(areaTexture, areaTexCoord, 0.0f).xy;
    }
    
    if(currentEdgel.x > 0.5f) {
        vec2 edgeDist = vec2(
            findTopEdgeEnd(screenCoord, maxSearchSteps),
            findBottomEdgeEnd(screenCoord, maxSearchSteps)
        );
        float crossEdgeTop = textureLod(edgelTexture, screenCoord + vec2(-0.25f / camera.screenWidth, edgeDist.x / camera.screenHeight), 0.0f).y;
        float crossEdgeBottom = textureLod(edgelTexture, screenCoord + vec2(-0.25f / camera.screenWidth, (edgeDist.y + 1.0f) / camera.screenHeight), 0.0f).y;

        vec2 areaTexCoord = vec2(
            (32.0f * round(4.0f * crossEdgeTop) + abs(edgeDist.x)) / (32.0f * 5.0f - 1.0f),
            1.0f - (32.0f * round(4.0f * crossEdgeBottom) + abs(edgeDist.y)) / (32.0f * 5.0f - 1.0f)
        );
        blendWeights.zw = textureLod(areaTexture, areaTexCoord, 0.0f).xy;
    }
    
    fragmentColor = blendWeights;
}