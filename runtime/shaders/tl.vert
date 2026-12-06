#version 450
// Direct3D 7 transformed and lit vertices (D3DTLVERTEX, FVF 0x1c4): x, y
// in render target pixels, z, rhw, diffuse and specular as BGRA bytes,
// one texture coordinate. Nothing is transformed or lit here: the
// position only moves from pixels to clip space.

layout(location = 0) in vec4 a_pos;
layout(location = 1) in vec4 a_diffuse;     // bytes B, G, R, A
layout(location = 2) in vec4 a_specular;
layout(location = 3) in vec2 a_uv;

layout(location = 0) out vec4 v_diffuse;
layout(location = 1) out vec4 v_specular;
layout(location = 2) out vec2 v_uv;
layout(location = 3) flat out vec4 f_diffuse;
layout(location = 4) flat out vec4 f_specular;

layout(set = 1, binding = 0) uniform Target {
    vec4 size;      // render target width, height
};

void main()
{
    // Direct3D 7 puts pixel centres on whole coordinates, SDL_GPU's
    // backends half a pixel further; without the shift every sprite
    // would sample between texels.
    vec2 p = a_pos.xy + 0.5;
    vec2 ndc = vec2(p.x / size.x * 2.0 - 1.0, 1.0 - p.y / size.y * 2.0);
    // rhw is 1/w: scaling by w makes the texture perspective correct, as
    // Direct3D interpolates it
    float w = a_pos.w > 0.0 ? 1.0 / a_pos.w : 1.0;
    gl_Position = vec4(ndc * w, clamp(a_pos.z, 0.0, 1.0) * w, w);
    v_diffuse = a_diffuse.zyxw;
    v_specular = a_specular.zyxw;
    f_diffuse = v_diffuse;
    f_specular = v_specular;
    v_uv = a_uv;
}
