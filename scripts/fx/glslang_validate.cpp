// glslang_validate.cpp - the real compiler in the sandbox's loop, at last.
//
// Why this exists (the player's log, 2.0.0's postmortem): every bundled shader the 2.0.0
// runtime emitted failed on the phone's Mali driver - 'not compiled:' with an EMPTY log
// line, four times - while my own regex checks passed all of them. My checks were
// substring games; the driver was the only real judge. This is glslang (mh4n's vendored
// 16.6.0, the same family the driver's compiler descends from) built into a small CLI:
// the emitted GLSL ES 3.20 in, the real verdict out. A shader counts as working when THIS
// says it does - and only then.
//
// Build: g++ -std=c++17 -I<mh4n glslang>/glslang -I<mh4n glslang> scripts/fx/glslang_validate.cpp \
//            scripts/glslang_build/libglslang.a -o /tmp/glslang_validate -lpthread
// Usage: glslang_validate <file.frag> [more.frag ...]   (each a full GLSL ES 3.20 source)
//        ... | glslang_validate -                        (stdin)
// Exit 0: all compiled. Else the failures with the real compiler's log, to the stderr.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "glslang/Public/ShaderLang.h"
#include "glslang/Include/glslang_c_shader_types.h"
#include "glslang/Public/ResourceLimits.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <file.frag> [-] ...\n", argv[0]);
        return 2;
    }
    glslang::InitializeProcess();
    bool all = true;
    for (int a = 1; a < argc; ++a) {
        std::string src;
        if (std::strcmp(argv[a], "-") == 0) {
            char buf[4096];
            size_t got;
            while ((got = std::fread(buf, 1, sizeof buf, stdin)) > 0) src.append(buf, got);
        } else {
            FILE* f = std::fopen(argv[a], "rb");
            if (!f) { std::fprintf(stderr, "FAIL open %s\n", argv[a]); all = false; continue; }
            char buf[4096];
            size_t got;
            while ((got = std::fread(buf, 1, sizeof buf, f)) > 0) src.append(buf, got);
            std::fclose(f);
        }
        // the input is a fragment shader for OpenGL ES 3.20 (the form the runtime emits
        // and the phone's driver takes: '#version 320 es')
        const char* const sv[1] = {src.c_str()};
        glslang::TShader shader(EShLangFragment);
        shader.setStrings(sv, 1);
        // the ES semantics: the '#version 320 es' in the source governs; the defaults
        // only matter for a source without a version, and the profile must be ES
        // PURE GLSL VALIDATION - the form the phone's driver takes (glslangValidator with
        // no -V): no client, so the SPIR-V-only rules (layout(location) on every
        // uniform, reserved 'x__y' identifiers) do not fire here.
        shader.setEnvInput(glslang::EShSourceGlsl, EShLangFragment, glslang::EShClientNone, 100);
        // the version: the source's own '#version NNN' when it has one; without one the
        // shader is ES 1.00 (the app's old screen shaders' form - texture2D, varying)
        int version = 320;
        {
            const std::size_t v = src.find("#version");
            if (v != std::string::npos)
                version = std::atoi(src.c_str() + v + 7);
            else
                version = 100;
        }
        if (!shader.parse(GetDefaultResources(), version, EEsProfile, false, false,
                          static_cast<EShMessages>(EShMsgCascadingErrors))) {
            std::fprintf(stderr, "FAIL %s:\n%s\n", argv[a], shader.getInfoLog());
            if (shader.getInfoDebugLog() && *shader.getInfoDebugLog())
                std::fprintf(stderr, "%s\n", shader.getInfoDebugLog());
            all = false;
        } else {
            std::printf("PASS %s\n", argv[a]);
        }
    }
    glslang::FinalizeProcess();
    return all ? 0 : 1;
}
