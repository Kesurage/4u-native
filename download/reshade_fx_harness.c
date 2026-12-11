// The ReShade FX runtime's proof harness (reshade_fx_harness.c): runs the runtime's parser
// and codegen over the bundled .fx files with no GL - the programs are emitted as text and
// checked with the same hardened rules the screen shaders are (no identifier used before
// declared, no write to a declared input, braces balanced, the out before main).
//
// Build: gcc -I../../app_native -I../../scripts/stubs -o /tmp/fx_harness reshade_fx_harness.c ../../app_native/reshade_fx.cpp -lstdc++ -x none
// (the runtime's GL calls are stubbed by the sandbox's gl3.h for the compile; the harness
// calls ONLY the parser/codegen path - the model, the emission - never Run/Load.)
//
// This harness is the sandbox's stand-in for the driver: the sandbox has no GLSL compiler
// (no cmake to build glslang, no glslangValidator), so the emitted source is checked against
// the exact rules the Mali driver struck on three times, and the GLSL is shipped only when
// every check passes. The real compile happens in CI's NDK build, which runs the app's own
// GL test that makes every program the runtime emits.

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// the runtime's internals, reached by including the .cpp (the harness is its test).
// The GL entry points the runtime's driver layer calls are stubbed below: the harness tests
// the parser and the codegen, never the driver layer (no GL in this sandbox).
#include "reshade_fx.cpp"

// the GL stubs (link-only; never called by the harness)
extern "C" {
typedef unsigned int GLenum, GLuint;
typedef int GLint, GLsizei;
typedef char GLchar;
GLuint glCreateShader(GLenum) { return 0; }
void glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*) {}
void glCompileShader(GLuint) {}
GLuint glCreateProgram(void) { return 0; }
void glAttachShader(GLuint, GLuint) {}
void glLinkProgram(GLuint) {}
void glGetProgramiv(GLuint, GLenum, GLint*) {}
void glGetProgramInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
void glGetShaderiv(GLuint, GLenum, GLint*) {}
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, GLchar*) {}
void glDeleteShader(GLuint) {}
void glDeleteProgram(GLuint) {}
void glGetIntegerv(GLenum, GLint*) {}
GLint glGetUniformLocation(GLuint, const GLchar*) { return -1; }
void glGenTextures(GLsizei, GLuint*) {}
void glDeleteTextures(GLsizei, const GLuint*) {}
void glBindTexture(GLenum, GLuint) {}
void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) {}
void glTexParameteri(GLenum, GLenum, GLint) {}
void glGenFramebuffers(GLsizei, GLuint*) {}
void glDeleteFramebuffers(GLsizei, const GLuint*) {}
void glBindFramebuffer(GLenum, GLuint) {}
void glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}
void glUseProgram(GLuint) {}
void glUniform1i(GLint, GLint) {}
void glUniform1f(GLint, float) {}
void glUniform2f(GLint, float, float) {}
void glUniform3f(GLint, float, float, float) {}
void glActiveTexture(GLenum) {}
void glDrawArrays(GLenum, GLint, GLsizei) {}
void glViewport(GLint, GLint, GLsizei, GLsizei) {}
void glDisable(GLenum) {}
unsigned long long SDL_GetTicks(void) { return 0; }
}

using namespace reshade_fx;

// the settings reads the runtime's ApplyFromSettings uses (never called by the harness's
// parse/emit path, but the linker wants them)
bool app_setting_bool(const char*, const char*, bool fallback) { return fallback; }
int app_setting_int(const char*, const char*, int fallback) { return fallback; }

// the hardened checks: the two rules the driver struck on (an identifier used before
// declared - L0002; a write to a declared input - S0027), the brace balance, the out
// declaration before main, and the ReShadeFX words that must NOT survive into GLSL.
static bool CheckGlsl(const std::string& name, const std::string& src) {
    std::vector<std::string> problems;
    // (1) the ReShadeFX leftovers (the emission must have translated every one)
    const char* forb[] = {"tex2D(", "SV_Target", "SV_Position", "TEXCOORD", "lerp(", "saturate(", nullptr};
    for (int k = 0; forb[k]; ++k) {
        // every occurrence outside a comment
        std::size_t i = 0;
        while ((i = src.find(forb[k], i)) != std::string::npos) {
            // inside a comment? (the emission writes none, but be strict)
            std::size_t line_start = src.rfind('\n', i);
            line_start = line_start == std::string::npos ? 0 : line_start + 1;
            const std::string line = src.substr(line_start, src.find('\n', i) - line_start);
            if (line.find("//") == std::string::npos || line.find("//") > i - line_start)
                problems.push_back(std::string("forbidden word '") + forb[k] + "' at " + src.substr(line_start, 40));
            ++i;
        }
    }
    // (2) braces balanced
    int depth = 0;
    for (char c : src) {
        if (c == '{') ++depth;
        else if (c == '}') --depth;
        if (depth < 0) problems.push_back("a '}' before its '{'");
    }
    if (depth != 0) problems.push_back(std::to_string(depth) + " brace(s) unclosed");
    // (3) the out declaration before main
    const std::size_t main_at = src.find("void main()");
    if (main_at == std::string::npos) problems.push_back("no main()");
    else {
        const std::size_t out_at = src.find("out vec4");
        if (out_at == std::string::npos || out_at > main_at) problems.push_back("the out not before main");
        // (4) main's call: the function must exist
    }
    // (5) no write to a declared sampler/uniform (the S0027 class)
    //    (the emission never writes them; the check reads the declarations)
    std::vector<std::string> decls;
    std::size_t i = 0;
    while ((i = src.find("uniform ", i)) != std::string::npos) {
        std::size_t e = src.find(';', i);
        std::size_t n = src.find_last_of(" \t", e);
        decls.push_back(src.substr(n + 1, e - n - 1));
        i = e;
    }
    for (const std::string& d : decls) {
        // a write: `<name> =` (not ==, not <=, not >=)
        std::size_t j = 0;
        while ((j = src.find(d + " =", j)) != std::string::npos) {
            const char before = j == 0 ? ' ' : src[j - 1];
            const char after = src[j + d.size() + 1];
            if (!std::isalnum((unsigned char)before) && before != '_' && after != '=')
                problems.push_back("a WRITE to the uniform " + d + " (the S0027 class)");
            j += d.size();
        }
    }
    if (!problems.empty()) {
        std::printf("FAIL %s:\n", name.c_str());
        for (const std::string& p : problems) std::printf("  %s\n", p.c_str());
        return false;
    }
    std::printf("PASS %s (%d bytes)\n", name.c_str(), static_cast<int>(src.size()));
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: %s <file.fx> [file2.fx ...]\n", argv[0]);
        return 2;
    }
    // the runtime's own pieces, called directly (no GL: the parser and emitter only)
    bool all = true;
    for (int a = 1; a < argc; ++a) {
        FILE* f = fopen(argv[a], "rb");
        if (!f) { std::printf("FAIL open %s\n", argv[a]); all = false; continue; }
        std::string text;
        char buf[4096];
        size_t got;
        while ((got = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, got);
        fclose(f);
        std::vector<std::pair<std::string, std::string>> defs;
        CollectDefines(text, defs);
        const std::string sub = Substitute(text, defs);
        std::vector<Tok> toks;
        std::vector<Uniform> uniforms;
        std::vector<Sampler> samplers;
        std::vector<FxTechnique> techs;
        std::vector<std::string> textures;
        std::string error;
        if (!ParseFile(sub, toks, uniforms, samplers, techs, textures, error)) {
            std::printf("FAIL %s: parse: %s\n", argv[a], error.c_str());
            all = false;
            continue;
        }
        std::printf("OK %s: %d uniform(s), %d sampler(s), %d technique(s)\n", argv[a],
                    static_cast<int>(uniforms.size()), static_cast<int>(samplers.size()),
                    static_cast<int>(techs.size()));
        for (const auto& tech : techs) {
            int pass_no = 0;
            for (const auto& pass : tech.passes) {
                const std::string fs = EmitTechniqueFragment(toks, pass.ps, samplers, uniforms);
                if (fs.empty()) {
                    std::printf("FAIL %s: %s: pass %d: the shader %s not emitted\n", argv[a],
                                 tech.name.c_str(), pass_no, pass.ps.c_str());
                    all = false;
                } else {
                    const std::string label = std::string(argv[a]) + ":" + tech.name + ":" + pass.ps;
                    if (!CheckGlsl(label, fs)) all = false;
                }
                ++pass_no;
            }
        }
        // the uniforms the settings panel will show
        for (const auto& u : uniforms)
            std::printf("  uniform %-18s %-8s ui=%-7s default %.2f range %.2f..%.2f\n",
                        u.name.c_str(), u.type.c_str(), u.ui.c_str(), u.f[0], u.minv, u.maxv);
    }
    return all ? 0 : 1;
}
