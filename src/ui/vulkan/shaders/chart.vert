#version 450

// Instanced 2D chart primitives: a unit quad is expanded to each instance's
// pixel rectangle inside the offscreen chart target (origin at card top-left,
// y pointing down, pixel coordinates).
layout(push_constant) uniform PushConstants {
    vec2 targetSize;
} pc;

layout(location = 0) in vec4 aRect;      // x, y, width, height (pixels)
layout(location = 1) in vec4 aRadii;     // radiusTop, radiusBottom, capHeight, shape
layout(location = 2) in vec4 aColor;     // straight RGBA, 0..1
layout(location = 3) in vec4 aCapColor;  // straight RGBA, 0..1

layout(location = 0) out vec4 vColor;
layout(location = 1) out vec4 vCapColor;
layout(location = 2) out vec2 vLocal;
layout(location = 3) out vec2 vSize;
layout(location = 4) out vec4 vParams;

void main() {
    // Two triangles (strip): (0,0) (1,0) (0,1) (1,1).
    vec2 corner = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1));
    vec2 size = aRect.zw;
    vec2 pos = aRect.xy + corner * size;
    vec2 ndc = (pos / pc.targetSize) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);

    vColor = aColor;
    vCapColor = aCapColor;
    vLocal = corner * size;
    vSize = size;
    vParams = aRadii;
}
