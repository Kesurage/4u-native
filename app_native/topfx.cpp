// Top-screen effects (topfx.h): SGSR 1 and the dual-Kawase bloom.
#include "topfx.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <strings.h>

#include "app_settings.h"
#include "game_options.h"
#include "shared_screens.h"

namespace {

// ---- Snapdragon Game Super Resolution 1 (Qualcomm Innovation Center, BSD-3-Clause: THIRD_PARTY_NOTICES), sgsr/v1's
// include/glsl/sgsr1_shader_mobile_edge_direction.frag as it ships (their UseEdgeDirection on, OperationMode 1,
// EdgeThreshold 8/255, EdgeSharpness 2.0 - ours 1.6, see the #define below), on this file's vertex (a fullscreen
// triangle's uv, as vec4, in their in_TEXCOORD0). One pass: textureGather votes an edge's direction round each output
// pixel and a Lanczos-like 12-tap scales and sharpens along it. Needs OpenGL ES 3.1 (textureGather).
constexpr const char* kSgsrVertex = R"(#version 310 es
out highp vec4 in_TEXCOORD0;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    in_TEXCOORD0 = vec4(p, p);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
constexpr const char* kSgsrFragment = R"(#version 310 es

//                  Copyright (c) 2025, Qualcomm Innovation Center, Inc. All rights reserved.
//                              SPDX-License-Identifier: BSD-3-Clause

precision mediump float;
precision highp int;

#define OperationMode 1
#define UseEdgeDirection
#define EdgeThreshold 8.0/255.0
// (1.1.4) 1.6, not Qualcomm's 2.0: at 2.0 the player saw "line shadows" beside the walls' edges - over-sharpening's
// ringing, a bright and a dark line along every high-contrast edge, now that SGSR 1 actually runs on their phone
// (1.1.3's fix). 1.6 keeps the edges crisp without the ring. (Their shader as it ships says 2.0.)
#define EdgeSharpness 1.6

uniform highp vec4 ViewportInfo[1];
uniform mediump sampler2D ps0;
// (1.1.3) the bloom's half-size result and its gain (topfx_draw's fuse: the two full-size combine and copy-back
// passes gone from this path too, as from FSR 1's in 1.1.2 - the player's phone runs this path and felt them)
uniform mediump sampler2D t_bloom;
// (1.3.14) the screen-space indirect's bounce, fused the same way as the bloom (the GI adds after
// the sharpening: its light lays over the result, not scaled by it). A colour-only bounce today -
// the depth export is the chain's next step, and this slot is where its visibility term lands.
uniform mediump sampler2D t_gi;
uniform float u_gi_gain;
uniform mediump float u_gain;

layout(location=0) in highp vec4 in_TEXCOORD0;
layout(location=0) out vec4 out_Target0;

float fastLanczos2(float x)
{
	float wA = x-4.0;
	float wB = x*wA-wA;
	wA *= wA;
	return wB*wA;
}

vec2 weightY(float dx, float dy, float c, vec3 data)
{
	float std = data.x;
	vec2 dir = data.yz;

	float edgeDis = ((dx*dir.y)+(dy*dir.x));
	float x = (((dx*dx)+(dy*dy))+((edgeDis*edgeDis)*((clamp(((c*c)*std),0.0,1.0)*0.7)+-1.0)));

	float w = fastLanczos2(x);
	return vec2(w, w * c);
}

vec2 edgeDirection(vec4 left, vec4 right)
{
	vec2 dir;
	float RxLz = (right.x + (-left.z));
	float RwLy = (right.w + (-left.y));
	vec2 delta;
	delta.x = (RxLz + RwLy);
	delta.y = (RxLz + (-RwLy));
	float lengthInv = inversesqrt((delta.x * delta.x+ 3.075740e-05) + (delta.y * delta.y));
	dir.x = (delta.x * lengthInv);
	dir.y = (delta.y * lengthInv);
	return dir;
}

void main()
{
	vec4 color;
	color.xyz = textureLod(ps0,in_TEXCOORD0.xy,0.0).xyz;

	highp float xCenter;
	xCenter = abs(in_TEXCOORD0.x+-0.5);
	highp float yCenter;
	yCenter = abs(in_TEXCOORD0.y+-0.5);

	if (true)
	{
		highp vec2 imgCoord = ((in_TEXCOORD0.xy*ViewportInfo[0].zw)+vec2(-0.5,0.5));
		highp vec2 imgCoordPixel = floor(imgCoord);
		highp vec2 coord = (imgCoordPixel*ViewportInfo[0].xy);
		vec2 pl = (imgCoord+(-imgCoordPixel));
		vec4  left = textureGather(ps0,coord, OperationMode);

		float edgeVote = abs(left.z - left.y) + abs(color[OperationMode] - left.y)  + abs(color[OperationMode] - left.z) ;
		if(edgeVote > EdgeThreshold)
		{
			coord.x += ViewportInfo[0].x;

			// (1.1.3) the qualifiers gone from the constructors: ESSL allows highp on a declaration, not inside an
			// expression (a constructor's qualifier is Adreno's leniency; Mali r32p1 rejects the shader whole - the
			// player's log: "Expected literal or '(', got 'highp'", and SGSR 1 fell back to bilinear without a word)
			vec4 right = textureGather(ps0,coord + vec2(ViewportInfo[0].x, 0.0), OperationMode);
			vec4 upDown;
			upDown.xy = textureGather(ps0,coord + vec2(0.0, -ViewportInfo[0].y),OperationMode).wz;
			upDown.zw  = textureGather(ps0,coord+ vec2(0.0, ViewportInfo[0].y), OperationMode).yx;

			float mean = (left.y+left.z+right.x+right.w)*0.25;
			left = left - vec4(mean);
			right = right - vec4(mean);
			upDown = upDown - vec4(mean);
			color.w =color[OperationMode] - mean;

			float sum = (((((abs(left.x)+abs(left.y))+abs(left.z))+abs(left.w))+(((abs(right.x)+abs(right.y))+abs(right.z))+abs(right.w)))+(((abs(upDown.x)+abs(upDown.y))+abs(upDown.z))+abs(upDown.w)));
			float sumMean = 1.014185e+01/sum;
			float std = (sumMean*sumMean);

			vec3 data = vec3(std, edgeDirection(left, right));
			vec2 aWY = weightY(pl.x, pl.y+1.0, upDown.x,data);
			aWY += weightY(pl.x-1.0, pl.y+1.0, upDown.y,data);
			aWY += weightY(pl.x-1.0, pl.y-2.0, upDown.z,data);
			aWY += weightY(pl.x, pl.y-2.0, upDown.w,data);
			aWY += weightY(pl.x+1.0, pl.y-1.0, left.x,data);
			aWY += weightY(pl.x, pl.y-1.0, left.y,data);
			aWY += weightY(pl.x, pl.y, left.z,data);
			aWY += weightY(pl.x+1.0, pl.y, left.w,data);
			aWY += weightY(pl.x-1.0, pl.y-1.0, right.x,data);
			aWY += weightY(pl.x-2.0, pl.y-1.0, right.y,data);
			aWY += weightY(pl.x-2.0, pl.y, right.z,data);
			aWY += weightY(pl.x-1.0, pl.y, right.w,data);

			float finalY = aWY.y/aWY.x;
			float maxY = max(max(left.y,left.z),max(right.x,right.w));
			float minY = min(min(left.y,left.z),min(right.x,right.w));
			float deltaY = clamp(EdgeSharpness*finalY, minY, maxY) -color.w;

			//smooth high contrast input
			deltaY = clamp(deltaY, -23.0 / 255.0, 23.0 / 255.0);

			color.x = clamp((color.x+deltaY),0.0,1.0);
			color.y = clamp((color.y+deltaY),0.0,1.0);
			color.z = clamp((color.z+deltaY),0.0,1.0);
		}
	}

	color.w = 1.0;  //assume alpha channel is not used
	// (1.1.3) the bloom added after the sharpening (the halo lays over the result, not sharpened by it): in_TEXCOORD0
	// is the output's uv, the same place in the half-size bloom picture. Added only when the gain is on (the sampler
	// unbound then: not read, and the ESSL spec's undefined-read worry does not apply to a guarded branch).
	if (u_gain > 0.0) {
		vec3 glow = texture(t_bloom, in_TEXCOORD0.xy).rgb * u_gain;
		color.xyz = min(color.xyz + glow, vec3(1.0));
	}
	// (1.3.14) the bounce adds unweighted by the scale (the GI chain already carried the strength)
	if (u_gi_gain > 0.0) {
		vec3 bounce = texture(t_gi, in_TEXCOORD0.xy).rgb * u_gi_gain;
		color.xyz = min(color.xyz + bounce, vec3(1.0));
	}
	out_Target0.xyzw = color;
}
)";

// ---- The bloom: the dual-filter (Kawase) chain. Down: four bilinear taps a source texel out on the diagonals; the
// bright pass's first down keeps only what is over the threshold (channel-wise, stretched back over what is left).
// Up: eight taps, the diagonals and the sides. Combine: the picture plus the bloom, by the strength.
constexpr const char* kBlurVertex = R"(#version 300 es
out highp vec2 v_uv;
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    v_uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";
constexpr const char* kDown = R"(#version 300 es
precision mediump float;
uniform sampler2D t;
uniform vec2 u_px;  // 1 / the source's width and height
in highp vec2 v_uv;
out vec4 o;
void main() {
    vec2 d = u_px;
    o = (texture(t, v_uv + vec2(d.x, d.y)) + texture(t, v_uv + vec2(-d.x, d.y)) +
         texture(t, v_uv + vec2(d.x, -d.y)) + texture(t, v_uv + vec2(-d.x, -d.y))) * 0.25;
}
)";
constexpr const char* kDownBright = R"(#version 300 es
precision mediump float;
uniform sampler2D t;
uniform vec2 u_px;
uniform float u_thr;  // 0..1, [Graphics] BloomThreshold
in highp vec2 v_uv;
out vec4 o;
void main() {
    vec2 d = u_px;
    vec4 s = (texture(t, v_uv + vec2(d.x, d.y)) + texture(t, v_uv + vec2(-d.x, d.y)) +
              texture(t, v_uv + vec2(d.x, -d.y)) + texture(t, v_uv + vec2(-d.x, -d.y))) * 0.25;
    // (1.1.4) a soft knee, not the hard cut 1.1 had: over the threshold fully bright, and the band under it (a
    // knee of 0.15 + 0.25 of the threshold's own range) fades in to full at the threshold - the player's "bloom
    // still not working" was their 95 % cutting at 242/255 AFTER this 4-tap average: only a sky region at 250+
    // could ever pass, and the game's bright things (a fireball, the sun on water) average out under it. With the
    // knee their own 95 shows the brightest things (250, 235 at 1.0, 220 at 0.7), and the threshold row still means
    // something (120/255 nothing at 95). The stretch-back stays the threshold's own: a pixel just over it reaches
    // 1.0, as before.
    float knee = 0.15 + 0.25 * (1.0 - u_thr);
    vec3 lo = vec3(u_thr - knee);
    vec3 over = max(s.rgb - vec3(u_thr), vec3(0.0)) + max(min(s.rgb, vec3(u_thr)) - lo, vec3(0.0));
    vec3 w = clamp((s.rgb - lo) / (vec3(u_thr) - lo + vec3(1e-5)), 0.0, 1.0);
    // (1.1.6) the player's vertical mask, their own numbers: the sky's top band glows at a QUARTER OF A
    // HALF of the middle's strength (0.125 - "sky bloom stay but very low like a quarter of a half from
    // native"), the ground's bottom band not at all ("should remove ground bloom"), the middle (the
    // weapons, the monsters, the fires) in full. The masks blend over the top and bottom fifths of the
    // picture: no seam at the horizon, the ground's last fifth fades out, the sky's first fades from an
    // eighth up to full. (v_uv.y 0 is the game picture's TOP here: DrawTarget's into_texture pass writes the
    // upright rows bottom-up in the FBO, and the chain's vertex maps v_uv 0 to the FBO's bottom - the two
    // meet at the game's top row. Verified through the chain: every pass shares this vertex, so the
    // orientation holds to the combine.)
    float m = 1.0;
    if (v_uv.y < 0.20) {
        m = mix(0.125, 1.0, clamp(v_uv.y / 0.20, 0.0, 1.0));
    } else if (v_uv.y > 0.75) {
        m = clamp((1.0 - v_uv.y) / 0.20, 0.0, 1.0);
    }
    o = vec4(min(over / max(1.0 - u_thr, 1e-3) * w, vec3(1.0)) * m, s.a);
}
)";
constexpr const char* kUp = R"(#version 300 es
precision mediump float;
uniform sampler2D t;
uniform vec2 u_px;
in highp vec2 v_uv;
out vec4 o;
void main() {
    vec2 d = u_px;
    vec4 s = texture(t, v_uv + vec2(d.x, d.y)) + texture(t, v_uv + vec2(-d.x, d.y));
    s += texture(t, v_uv + vec2(d.x, -d.y)) + texture(t, v_uv + vec2(-d.x, -d.y));
    s += texture(t, v_uv + vec2(d.x, 0.0)) + texture(t, v_uv + vec2(-d.x, 0.0));
    s += texture(t, v_uv + vec2(0.0, d.y)) + texture(t, v_uv + vec2(0.0, -d.y));
    o = s * 0.125;
}
)";
constexpr const char* kCombine = R"(#version 300 es
precision mediump float;
uniform sampler2D t;      // the picture
uniform sampler2D t_bloom;  // the chain's result, its half size
uniform float u_gain;     // [Graphics] BloomStrength, 0..1
in highp vec2 v_uv;
out vec4 o;
void main() {
    vec4 base = texture(t, v_uv);
    vec4 bloom = texture(t_bloom, v_uv);
    o = vec4(min(base.rgb + bloom.rgb * u_gain, vec3(1.0)), base.a);
}
)";
constexpr const char* kCopy = R"(#version 300 es
precision mediump float;
uniform sampler2D t;
in highp vec2 v_uv;
out vec4 o;
void main() { o = texture(t, v_uv); }
)";

struct Tex {
    SDL_Texture* sdl = nullptr;
    GLuint name = 0;
    int w = 0, h = 0;
};
struct State {
    int mode = 0;  // 0 off, 1 sgsr1
    bool bloom = false;
    float gain = 0.35f, thr = 0.6f;
    bool ps1 = false;
    int tried = 0;      // 1 the programs are made, -1 they can't be (said once)
    bool sgsr_ok = false;
    GLuint sgsr = 0, down = 0, down_bright = 0, p_up = 0, combine = 0, copy = 0, fbo = 0;
    GLint sgsr_vp = -1, sgsr_t = -1, down_px = -1, down_t = -1, db_px = -1, db_thr = -1, db_t = -1, up_px = -1,
          up_t = -1, cb_t = -1, cb_b = -1, cb_gain = -1, copy_t = -1;
    GLint sgsr_bloom = -1, sgsr_gain = -1;  // (1.1.3: the SGSR pass's fused bloom)
    GLint sgsr_gi = -1, sgsr_gi_gain = -1;  // (1.3.14: the fused indirect bounce)
    Tex up, out, b0, b1, b2, comb;
    unsigned said_drawn = 0;
} g;

GLuint Compile(GLenum kind, const char* text) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "[Warning] App: topfx's shader: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
GLuint Link(const char* vertex, const char* fragment) {
    const GLuint vs = Compile(GL_VERTEX_SHADER, vertex), fs = Compile(GL_FRAGMENT_SHADER, fragment);
    GLuint p = 0;
    if (vs && fs) {
        p = glCreateProgram();
        glAttachShader(p, vs);
        glAttachShader(p, fs);
        glLinkProgram(p);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            glGetProgramInfoLog(p, sizeof log, nullptr, log);
            std::fprintf(stderr, "[Warning] App: topfx's program: %s\n", log);
            glDeleteProgram(p);
            p = 0;
        }
    }
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return p;
}
bool Setup() {
    if (g.tried) return g.tried > 0;
    g.tried = -1;
    const char* ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    int major = 0, minor = 0;
    const bool es3 = ver != nullptr && std::sscanf(ver, "OpenGL ES %d.%d", &major, &minor) == 2 && major >= 3;
    if (!es3) {
        std::fprintf(stderr, "[Info] App: topfx needs OpenGL ES 3.0 (this context: %s): the top screen is drawn as before\n",
                     ver ? ver : "?");
        return false;
    }
    g.sgsr_ok = false;
    if (g.mode == 1) {
        if (major > 3 || minor >= 1) {
            g.sgsr = Link(kSgsrVertex, kSgsrFragment);
            if (g.sgsr) {
                g.sgsr_vp = glGetUniformLocation(g.sgsr, "ViewportInfo[0]");
                if (g.sgsr_vp < 0) g.sgsr_vp = glGetUniformLocation(g.sgsr, "ViewportInfo");
                g.sgsr_t = glGetUniformLocation(g.sgsr, "ps0");
                // (1.1.3) the bloom's own uniform locations (the fuse below; -1 when the driver dropped the dead
                // sampler, gain 0: never read, the add off - and that is fine)
                g.sgsr_bloom = glGetUniformLocation(g.sgsr, "t_bloom");
                g.sgsr_gi = glGetUniformLocation(g.sgsr, "t_gi");
                g.sgsr_gi_gain = glGetUniformLocation(g.sgsr, "u_gi_gain");
                g.sgsr_gain = glGetUniformLocation(g.sgsr, "u_gain");
                g.sgsr_ok = g.sgsr_vp >= 0 && g.sgsr_t >= 0;
                if (!g.sgsr_ok) std::fprintf(stderr, "[Warning] App: SGSR 1's uniforms not found: the top screen scales bilinearly\n");
            } else {
                std::fprintf(stderr, "[Info] App: SGSR 1's shader could not be made: the top screen scales bilinearly\n");
            }
        } else {
            std::fprintf(stderr, "[Info] App: SGSR 1 needs OpenGL ES 3.1 (this context: %s): the top screen scales bilinearly\n", ver);
        }
    }
    if (g.bloom) {
        g.down = Link(kBlurVertex, kDown);
        g.down_bright = Link(kBlurVertex, kDownBright);
        g.p_up = Link(kBlurVertex, kUp);
        g.combine = Link(kBlurVertex, kCombine);
        g.copy = Link(kBlurVertex, kCopy);
        if (!g.down || !g.down_bright || !g.p_up || !g.combine || !g.copy) {
            std::fprintf(stderr, "[Info] App: the bloom's shaders could not be made: no bloom\n");
        } else {
            g.down_px = glGetUniformLocation(g.down, "u_px"), g.down_t = glGetUniformLocation(g.down, "t");
            g.db_px = glGetUniformLocation(g.down_bright, "u_px"), g.db_thr = glGetUniformLocation(g.down_bright, "u_thr"),
            g.db_t = glGetUniformLocation(g.down_bright, "t");
            g.up_px = glGetUniformLocation(g.p_up, "u_px"), g.up_t = glGetUniformLocation(g.p_up, "t");
            g.cb_t = glGetUniformLocation(g.combine, "t"), g.cb_b = glGetUniformLocation(g.combine, "t_bloom"),
            g.cb_gain = glGetUniformLocation(g.combine, "u_gain");
            g.copy_t = glGetUniformLocation(g.copy, "t");
        }
    }
    glGenFramebuffers(1, &g.fbo);
    g.tried = 1;
    std::fprintf(stderr, "[Info] App: topfx ready (%s)%s%s\n", ver,
                 g.mode == 1 ? (g.sgsr_ok ? ", SGSR 1 on" : ", SGSR 1 unavailable") : "",
                 g.bloom && g.down && g.p_up ? ", bloom on" : "");
    return true;
}
void Free(Tex& t) {
    if (t.sdl) SDL_DestroyTexture(t.sdl);
    t = Tex{};
}
bool Sized(SDL_Renderer* r, Tex& t, int w, int h) {
    if (t.sdl && t.w == w && t.h == h) return true;
    Free(t);
    t.sdl = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!t.sdl) return false;
    SDL_SetTextureScaleMode(t.sdl, SDL_SCALEMODE_LINEAR);
    t.name = static_cast<GLuint>(SDL_GetNumberProperty(SDL_GetTextureProperties(t.sdl), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
    t.w = w, t.h = h;
    return t.name != 0;
}
// One pass: `program` from `src` into `dst`, the whole of it
void Pass(GLuint program, GLint sampler, const Tex& src, const Tex& dst, GLuint fbo) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst.name, 0);
    glViewport(0, 0, dst.w, dst.h);
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src.name);
    glUniform1i(sampler, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
// SDL's renderer's GL state, kept and put back round the raw-GL passes (as fsr1.cpp does)
struct GLSave {
    GLint fbo = 0, prog = 0, active = 0, vp[4] = {}, tex0 = 0, buf = 0, attr[3] = {};
    GLboolean blend = GL_FALSE, scissor = GL_FALSE;
    void Take() {
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        glGetIntegerv(GL_VIEWPORT, vp);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buf);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
        for (int i = 0; i < 3; ++i) glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attr[i]);
        blend = glIsEnabled(GL_BLEND);
        scissor = glIsEnabled(GL_SCISSOR_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        for (int i = 0; i < 3; ++i) glDisableVertexAttribArray(i);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    void Give() {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex0);
        glActiveTexture(active);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glUseProgram(prog);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        glBindBuffer(GL_ARRAY_BUFFER, buf);
        for (int i = 0; i < 3; ++i) attr[i] ? glEnableVertexAttribArray(i) : glDisableVertexAttribArray(i);
        blend ? glEnable(GL_BLEND) : glDisable(GL_BLEND);
        scissor ? glEnable(GL_SCISSOR_TEST) : glDisable(GL_SCISSOR_TEST);
    }
};
// (1.1.2) the chain alone - bright pass down to half, two more downs, two ups - into g.b0 (half the picture's size):
// for the caller to add as it scales (fsr1's EASU takes it as a second sampler), which saves the old combine and
// copy-back passes, both the picture's full size, that made the bloom cost a full-res pair on top of a quarter-res
// chain (the player's "turning on bloom from the main side just tanks fps").
void BloomChainToHalf(const Tex& base, SDL_Renderer* renderer) {
    if (!g.down_bright || !g.down || !g.p_up) return;
    const int hw = std::max(1, base.w / 2), hh = std::max(1, base.h / 2);
    const int qw = std::max(1, base.w / 4), qh = std::max(1, base.h / 4);
    const int ew = std::max(1, base.w / 8), eh = std::max(1, base.h / 8);
    if (!Sized(renderer, g.b0, hw, hh) || !Sized(renderer, g.b1, qw, qh) || !Sized(renderer, g.b2, ew, eh)) return;
    // bright pass and down to half, down to a quarter, down to an eighth, and back up the two steps
    glUseProgram(g.down_bright);
    glUniform2f(g.db_px, 1.0f / base.w, 1.0f / base.h);
    glUniform1f(g.db_thr, g.thr);
    Pass(g.down_bright, g.db_t, base, g.b0, g.fbo);
    glUniform2f(g.down_px, 1.0f / g.b0.w, 1.0f / g.b0.h);
    Pass(g.down, g.down_t, g.b0, g.b1, g.fbo);
    glUniform2f(g.down_px, 1.0f / g.b1.w, 1.0f / g.b1.h);
    Pass(g.down, g.down_t, g.b1, g.b2, g.fbo);
    glUniform2f(g.up_px, 1.0f / g.b2.w, 1.0f / g.b2.h);
    Pass(g.p_up, g.up_t, g.b2, g.b1, g.fbo);
    glUniform2f(g.up_px, 1.0f / g.b1.w, 1.0f / g.b1.h);
    Pass(g.p_up, g.up_t, g.b1, g.b0, g.fbo);
}

// The bloom chain on the picture `base` (its texture bound as it is), the result copied back into it. Call with SDL's
// state taken (GLSave) and g's textures made.
void BloomChain(const Tex& base, SDL_Renderer* renderer) {
    if (!g.down_bright || !g.down || !g.p_up || !g.combine || !g.copy) return;
    BloomChainToHalf(base, renderer);
    if (!Sized(renderer, g.comb, base.w, base.h)) return;
    // the picture plus the bloom, and the copy back into it (the FSR's and SGSR's input is this texture)
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.comb.name, 0);
    glViewport(0, 0, g.comb.w, g.comb.h);
    glUseProgram(g.combine);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, base.name);
    glUniform1i(g.cb_t, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.b0.name);
    glUniform1i(g.cb_b, 1);
    glUniform1f(g.cb_gain, g.gain);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    Pass(g.copy, g.copy_t, g.comb, base, g.fbo);
}

}  // namespace

void topfx_set() {
    topfx_gi_set();  // (1.3.14) the indirect chain reads its rows with the same call
    const bool ps1 = app_setting_bool("Graphics", "Ps1Filter", false) ||
                     app_low_end_level(app_setting("Graphics", "LowEnd", "off")) == LOW_END_BRICK;
    // (1.1.9) the tuned bloom is gone for good, per the player's word ("remove the bloom tuned and fix
    // the bloom itself... through the original port"): the chain never runs now, whatever any old ini's
    // rows say (Bloom=on of the tuned days, BloomStrength, BloomThreshold - none read). What glows is
    // the game's own engine bloom (mh4u.ini's bloom, the Engine bloom rows; its pass restored in the
    // port) toned by bloom_intensity. SGSR 1 stays: topfx_draw is its path, the bloom dead in it.
    topfx_set_values(!strcasecmp(app_setting("Graphics", "Upscale", "smooth").c_str(), "sgsr1") && !ps1,
                     false, 0.0f, 0.6f, ps1);
}

void topfx_set_values(bool sgsr, bool bloom, float gain, float thr, bool ps1) {
    const int mode = sgsr && !ps1 ? 1 : 0;
    thr = std::clamp(thr, 0.0f, 0.95f);  // (1.1.1: at 1.0 nothing is over it - no glow at all)
    bloom = bloom && !ps1;
    if (mode != g.mode) std::fprintf(stderr, "[Info] App: the top screen's scale %s\n", mode == 1 ? "SGSR 1 (when shown larger than its picture)" : "as before");
    if (bloom != g.bloom) std::fprintf(stderr, "[Info] App: bloom %s\n", bloom ? "on" : "off");
    g.mode = mode, g.bloom = bloom, g.gain = gain, g.thr = thr, g.ps1 = ps1;
    // (the settings' panel sets these live, from its draft: the programs are made once for the context, so a mode
    // that came after a first build without it has its programs made the next time Setup runs)
    if (g.tried == 1 && ((g.mode == 1 && !g.sgsr_ok) || (g.bloom && !g.down))) g.tried = 0;
}

bool topfx_draw(SDL_Renderer* renderer, SharedScreenView& view, const SDL_FRect& dst, int win_w, int win_h) {
    // (1.1.2) the bloom with no strength asks for no work: the chain would run and add nothing
    // (1.3.15: the 'does not work' bug, owned) this early return kept the indirect bounce from
    // EVER running unless bloom or SGSR was on - the player's default (Upscale = fsr1, bloom off)
    // left the toggle dead. The chain now runs on every path: the bounce is computed whenever it
    // is on, and with no scaler to fuse it (fsr1, native, smooth) it is added back in place by
    // one pass at the end (topfx_gi_add).
    const bool gi_wanted = topfx_gi_on() && !g.ps1;
    if (g.ps1 || (g.tried < 0) ||
        (!g.bloom && g.mode == 0 && !gi_wanted) ||
        (g.bloom && g.gain <= 0.0f && g.mode != 1 && !gi_wanted) ||
        (view.texture == nullptr && !view.target))
        return false;
    const int pw = view.width, ph = view.height;
    const int dw = static_cast<int>(std::lround(dst.w)), dh = static_cast<int>(std::lround(dst.h));
    if (pw <= 0 || ph <= 0 || (dw <= pw && dh <= ph) || dw > 8192 || dh > 8192) return false;
    SDL_FlushRenderer(renderer);
    if (!Setup()) return false;
    if (!Sized(renderer, g.up, pw, ph) || (g.mode == 1 && g.sgsr_ok && !Sized(renderer, g.out, dw, dh))) {
        std::fprintf(stderr, "[Warning] App: topfx's pictures (%dx%d) could not be made: drawn as before\n", pw, ph);
        Free(g.up), Free(g.out), Free(g.b0), Free(g.b1), Free(g.b2), Free(g.comb);
        g.tried = -1;
        return false;
    }
    // 0. the picture upright, at its own size (the window's own pass for it, into an SDL render target)
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, g.up.sdl);
    shared_screens_draw_upright(view, pw, ph);
    SDL_SetRenderTarget(renderer, before);
    SDL_FlushRenderer(renderer);
    // 1. + 2. the bloom and the scale, fused where they can be. (1.1.3) the SGSR pass adds the bloom itself (as FSR
    // 1's EASU has since 1.1.2): the chain runs to its half-size result alone - the combine and the copy-back, two
    // passes at the picture's full size, are gone from this path too (the player's phone runs it: "turning on bloom
    // just tanks fps"). Gain 0: no chain at all. SGSR unavailable (a driver without ES 3.1, or the shader failed -
    // the Mali case 1.1.3 fixes): the in-place chain stands in, as FSR 1 unavailable did before.
    // (1.3.14) the indirect bounce, made before the scale (the SGSR pass adds it fused): half
    // size, denoised, the chain's own two passes. Off/uncompiled: 0, nothing added, no cost.
    GLuint gi_tex = 0;
    {
        GLSave s;
        s.Take();
        gi_tex = topfx_gi_bounce(g.up.name, pw, ph, renderer);
        s.Give();
    }
    const bool fused = g.mode == 1 && g.sgsr_ok && g.bloom && g.gain > 0.0f;
    GLuint bloom_tex = 0;
    if (g.bloom && g.gain > 0.0f) {
        GLSave s;
        s.Take();
        if (fused) {
            BloomChainToHalf(g.up, renderer);
            bloom_tex = g.b0.name;
        } else {
            BloomChain(g.up, renderer);
        }
        s.Give();
        SDL_FlushRenderer(renderer);
    }
    // 2. SGSR 1: the picture scaled and sharpened in one pass to the size it is shown at
    SDL_Texture* shown = g.up.sdl;
    int sw = pw, sh = ph;
    if (g.mode == 1 && g.sgsr_ok) {
        GLSave s;
        s.Take();
        glUseProgram(g.sgsr);
        glUniform4f(g.sgsr_vp, 1.0f / pw, 1.0f / ph, static_cast<float>(pw), static_cast<float>(ph));
        // (1.1.3) the bloom's tap bound in with the picture, its gain told (0: the add off, the sampler unread)
        if (g.sgsr_gain >= 0) glUniform1f(g.sgsr_gain, fused && bloom_tex != 0 ? g.gain : 0.0f);
        // (1.3.14) the bounce's sampler and its gain (1.0: the chain carried the strength; 0 with
        // no bounce leaves the guarded branch dark and the sampler unread)
        if (g.sgsr_gi_gain >= 0) glUniform1f(g.sgsr_gi_gain, gi_tex != 0 ? 1.0f : 0.0f);
        if (g.sgsr_gi >= 0) glUniform1i(g.sgsr_gi, 2);
        const bool fused_gi = gi_tex != 0 && g.sgsr_gi >= 0;
        if ((fused && bloom_tex != 0 && g.sgsr_bloom >= 0) || fused_gi) {
            glUniform1i(g.sgsr_bloom, 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, g.up.name);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, fused && bloom_tex != 0 ? bloom_tex : g.up.name);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, gi_tex != 0 ? gi_tex : g.up.name);
            glActiveTexture(GL_TEXTURE0);
            glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.out.name, 0);
            glViewport(0, 0, g.out.w, g.out.h);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        } else {
            Pass(g.sgsr, g.sgsr_t, g.up, g.out, g.fbo);
        }
        if (bloom_tex != 0) {  // (the bloom's sampler off unit 1: the state back as it was)
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        if (gi_tex != 0) {  // (1.3.14: the bounce's sampler off unit 2, the same)
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        s.Give();
        SDL_FlushRenderer(renderer);
        shown = g.out.sdl, sw = dw, sh = dh;
    } else if (gi_tex != 0) {
        // (1.3.15: the 'does not work' fix) no scaler ran to fuse the bounce (Upscale = fsr1,
        // smooth, or native - the default fsr1 was the dead path): add it in place, one
        // full-size pass, and show the twin.
        GLSave s;
        s.Take();
        const bool added = topfx_gi_add(g.up.name, pw, ph, renderer, gi_tex);
        s.Give();
        if (added && topfx_gi_added() != nullptr) shown = topfx_gi_added();
    }
    // 3. drawn as a screen SDL would draw, at its size: the colour filter (and the grade) goes on it as on the game's own
    SharedScreenView out;
    out.texture = shown;
    out.top = true;
    out.source = SDL_FRect{0, 0, static_cast<float>(sw), static_cast<float>(sh)};
    out.width = sw, out.height = sh;
    shared_screens_draw(out, dst, win_w, win_h);
    if (g.said_drawn++ == 0)
        std::fprintf(stderr, "[Info] App: topfx: the top screen %dx%d shown at %dx%d%s%s\n", pw, ph, dw, dh,
                     g.mode == 1 && g.sgsr_ok ? ", SGSR 1" : g.bloom ? ", bloom" : "",
                     gi_tex != 0 ? ", indirect" : "");
    return true;
}

// (1.3.16) The native-res path (no scaler runs: the picture shows at its own size, both
// fsr1_draw and topfx_draw decline). The 1.3.15 form fed the VIEW's texture to the chain - a
// render target's imported EGL image on the player's phone, sampled as if a plain picture,
// and the twin was then drawn through a copied view whose gl_name still pointed at the
// ORIGINAL: DrawTarget re-read the old image and the bounce never showed ('still does not
// work', their word). This form uses the same machinery topfx_draw itself uses: the view
// drawn upright into topfx's own picture (g.up), the bounce computed from and added to THAT
// (plain GL textures only), the twin handed back for the caller's plain-texture draw. Null:
// draw the view as before (off, uncompiled, or the picture could not be made).
SDL_Texture* topfx_gi_enhance(SDL_Renderer* renderer, SharedScreenView& view) {
    if (!topfx_gi_on() || view.width <= 0 || view.height <= 0) return nullptr;
    SDL_FlushRenderer(renderer);
    if (!Setup()) return nullptr;
    if (!Sized(renderer, g.up, view.width, view.height)) {
        std::fprintf(stderr, "[Warning] App: topfx's picture (%dx%d) could not be made: drawn as before\n",
                     view.width, view.height);
        Free(g.up);
        g.tried = -1;
        return nullptr;
    }
    // the view upright, at its own size, into topfx's own picture (topfx_draw's own step 0)
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, g.up.sdl);
    shared_screens_draw_upright(view, view.width, view.height);
    SDL_SetRenderTarget(renderer, before);
    SDL_FlushRenderer(renderer);
    // the bounce of that picture, added in place into the twin (all plain GL textures)
    if (!topfx_gi_add(g.up.name, view.width, view.height, renderer)) return nullptr;
    return topfx_gi_added();
}

bool topfx_bloom(SDL_Renderer* renderer, SDL_Texture* picture, int w, int h) {
    if (!g.bloom || g.tried < 0 || g.gain <= 0.0f || picture == nullptr || w <= 0 || h <= 0) return false;
    SDL_FlushRenderer(renderer);
    if (!Setup()) return false;
    const GLuint name = static_cast<GLuint>(
        SDL_GetNumberProperty(SDL_GetTextureProperties(picture), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
    if (name == 0) return false;
    Tex base;
    base.sdl = picture, base.name = name, base.w = w, base.h = h;
    GLSave s;
    s.Take();
    BloomChain(base, renderer);
    s.Give();
    SDL_FlushRenderer(renderer);
    return true;
}

// (1.1.2) the bloom's half-size result alone, for fsr1's EASU to add as it scales (the two full-size passes of the old
// in-place chain gone). The caller owns the texture: it is fsr1's, drawn once into its own render target first. Gain 0
// (or the bloom off): false, nothing made.
bool topfx_bloom_result(SDL_Renderer* renderer, SDL_Texture* picture, int w, int h, unsigned int* out_name, int* out_w,
                        int* out_h, float* out_gain) {
    *out_name = 0, *out_w = 0, *out_h = 0, *out_gain = 0.0f;
    if (!g.bloom || g.tried < 0 || g.gain <= 0.0f || picture == nullptr || w <= 0 || h <= 0) return false;
    SDL_FlushRenderer(renderer);
    if (!Setup()) return false;
    if (!g.down_bright || !g.down || !g.p_up) return false;
    const GLuint name = static_cast<GLuint>(
        SDL_GetNumberProperty(SDL_GetTextureProperties(picture), SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER, 0));
    if (name == 0) return false;
    Tex base;
    base.sdl = picture, base.name = name, base.w = w, base.h = h;
    GLSave s;
    s.Take();
    BloomChainToHalf(base, renderer);
    s.Give();
    SDL_FlushRenderer(renderer);
    if (g.b0.name == 0) return false;
    *out_name = g.b0.name, *out_w = g.b0.w, *out_h = g.b0.h, *out_gain = g.gain;
    return true;
}

void topfx_reset() {
    topfx_gi_reset();  // (1.3.14) the indirect chain's programs and pictures with ours
    g.up = g.out = g.b0 = g.b1 = g.b2 = g.comb = Tex{};  // (the textures went with the context: SDL makes its own again)
    g.sgsr = g.down = g.down_bright = g.p_up = g.combine = g.copy = g.fbo = 0;
    g.tried = 0;
}
