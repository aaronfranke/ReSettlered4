#version 450
// Texture stage 0 with Direct3D 7's defaults, the only setup GfxEngine
// uses: colour is texture times diffuse, alpha is the texture's, and the
// specular colour is added when SPECULARENABLE is on. Flat shading takes
// the provoking vertex's colours: the first, as in Direct3D 7, on Vulkan
// and Direct3D 12; Metal takes the last.

layout(location = 0) in vec4 v_diffuse;
layout(location = 1) in vec4 v_specular;
layout(location = 2) in vec2 v_uv;
layout(location = 3) flat in vec4 f_diffuse;
layout(location = 4) flat in vec4 f_specular;

layout(location = 0) out vec4 o_color;

layout(set = 2, binding = 0) uniform sampler2D u_texture;

layout(set = 3, binding = 0) uniform Mode {
    vec4 mode;      // x: flat shading, y: specular on
};

void main()
{
    vec4 d = mode.x > 0.5 ? f_diffuse : v_diffuse;
    vec4 s = mode.x > 0.5 ? f_specular : v_specular;
    vec4 t = texture(u_texture, v_uv);
    vec3 rgb = t.rgb * d.rgb;
    if (mode.y > 0.5)
        rgb = min(rgb + s.rgb, vec3(1.0));
    o_color = vec4(rgb, t.a);
}
