#version 450

layout(location = 0) in vec4 vColor;
layout(location = 1) in vec4 vCapColor;
layout(location = 2) in vec2 vLocal;
layout(location = 3) in vec2 vSize;
layout(location = 4) in vec4 vParams;  // radiusTop, radiusBottom, capHeight, shape

layout(location = 0) out vec4 outColor;

// Signed distance to a box with independent top / bottom corner radii.
float roundedBoxDistance(vec2 p, vec2 halfSize, float rTop, float rBottom) {
    float limit = min(halfSize.x, halfSize.y);
    float r = min((p.y < 0.0) ? rTop : rBottom, limit);
    vec2 q = abs(p) - halfSize + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

void main() {
    vec4 color = vColor;
    float alpha = 0.0;

    if (vParams.w > 0.5) {
        // Downward-pointing triangle filling the instance rectangle
        // (used for the active-element markers in the chart's top lane).
        vec2 s = max(vSize, vec2(0.001));
        float halfW = s.x * 0.5;
        float k = halfW / s.y;
        float norm = sqrt(1.0 + k * k);
        float dLeft = (vLocal.x - k * vLocal.y) / norm;
        float dRight = ((s.x - vLocal.x) - k * vLocal.y) / norm;
        float dTop = vLocal.y;
        float d = min(min(dLeft, dRight), dTop);
        alpha = clamp(0.5 + d, 0.0, 1.0);
    } else {
        vec2 halfSize = vSize * 0.5;
        float sd = roundedBoxDistance(vLocal - halfSize, halfSize, vParams.x, vParams.y);
        alpha = clamp(0.5 - sd, 0.0, 1.0);
        if (vParams.z > 0.0 && vLocal.y < vParams.z) {
            color = vCapColor;
        }
    }

    // Premultiplied output: the blend state composites with
    // (ONE, ONE_MINUS_SRC_ALPHA), so overlapping primitives blend correctly
    // and the read-back DIB can be alpha-blended over the GDI+ card chrome.
    float a = alpha * color.a;
    outColor = vec4(color.rgb * a, a);
}
