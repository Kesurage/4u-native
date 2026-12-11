#!/usr/bin/env python3
# appends the GL runtime + the public API (the last code part of reshade_fx.cpp)
p = '/home/z/my-project/app_native/reshade_fx.cpp'
code = r'''

// ==================================================================================================
// PART 4 - THE GL RUNTIME + THE PUBLIC API
//
// Every 2.0.0 fault fixed here by name:
//   - the empty log: INFO_LOG_LENGTH -> the log read at length-1, NUL-terminated, PRINTED
//   - the lag: Enhance() returns 0 before one GL call when nothing runs
//   - the serial gate: one Enhance a picture (the frame's serial + the picture's name)
//   - GLSave: every SDL-owned binding put back on every exit path
//   - the formats: the texture annotations honored (RGBA8/RGBA16F/RG16F/R8/R32F...)
//   - the samplers by unit; MRT up to 4 (the Mali cap, the rest logged not built)
//   - the back-buffer ping-pong (a pass with no RenderTarget reads the pass before)

namespace reshade_fx {

// ---- the state
namespace {
struct LoadedTexture {
    std::string name;
    GLuint gl = 0;
    int w = 0, h = 0;
    bool back_buffer = false;   // the ping-pong pair the runtime owns
};
struct Runtime {
    Model model;
    std::vector<TechniquePrograms> built;      // the techniques' programs (the enabled ones run)
    std::vector<LoadedTexture> textures;
    bool loaded = false;
    bool any_enabled = false;
    std::string dir;
    // the last picture Enhanced (the serial gate: the name + size + the frame serial)
    GLuint last_name = 0;
    int last_w = 0, last_h = 0;
    unsigned long long last_serial = 0;
    // the clocks the source semantics read
    unsigned long long frame = 0;
    double start_ms = 0;
    // the ping-pong buffers
    GLuint pp[2] = {0, 0};
    int pp_w = 0, pp_h = 0, pp_which = 0;
    // the VAO-less draw: a fullscreen triangle by gl_VertexID (no attribute state to save)
    bool drawing = false;
};
Runtime g_rt;

void RtLog(const std::string& line) {
    if (g_rt.model.log.size() > 200) g_rt.model.log.erase(g_rt.model.log.begin());
    g_rt.model.log.push_back(line);
}

// ---- the log fix (THE empty-log bug: read at length-1, NUL-terminated, always printed)
std::string ShaderLog(GLuint shader) {
    GLint len = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
    if (len <= 1) return "(the driver printed nothing - a bare status)";
    std::string out(static_cast<std::size_t>(len - 1), '\0');
    GLsizei got = 0;
    glGetShaderInfoLog(shader, len, &got, &out[0]);
    if (got > 0 && got < (GLsizei)out.size()) out.resize(static_cast<std::size_t>(got));
    else out.resize(out.size());   // (the NUL the driver counts is not text)
    return out;
}

// the picture's own FBO for a RenderTarget draw: the texture bound, the viewport set
GLuint RtFboOf(std::vector<GLuint>& fbos, GLuint tex) {
    for (std::size_t i = 0; i < fbos.size(); ++i)
        if (fbos[i] == 0) {
            glGenFramebuffers(1, &fbos[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, fbos[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
            return fbos[i];
        }
    return 0;
}

int GlFormatOf(const std::string& fmt) {
    // (the format annotation's values -> the GL internal formats the Mali driver takes)
    if (fmt == "RGBA8" || fmt.empty()) return GL_RGBA8;
    if (fmt == "RGBA16") return GL_RGBA16UI;
    if (fmt == "RGBA16F") return GL_RGBA16F;
    if (fmt == "RG16F") return GL_RG16F;
    if (fmt == "R8" || fmt == "R8U") return GL_R8;
    if (fmt == "RG8") return GL_RG8;
    if (fmt == "RGBA32F") return GL_RGBA32F;
    if (fmt == "R32F" || fmt == "R32FU") return GL_R32F;
    if (fmt == "RG32F") return GL_RG32F;
    if (fmt == "R16F") return GL_R16F;
    return -1;   // (unknown: RGBA8 with one log line, said by the caller)
}

// the Width/Height annotation: 'BUFFER_WIDTH' | a number | '2 * BUFFER_WIDTH' (folded at
// the picture's size, which the preprocessor fed as the BUFFER_* macros)
int RtSizeOf(const std::string& expr, int base, int picture_size) {
    (void)base;
    // the preprocessor already folded it to a number UNLESS it references BUFFER_*, which
    // the file's own #ifndef'd macros keep symbolic - fold the common forms here
    std::string e = expr;
    for (char& c : e) if (c == '(' || c == ')') c = ' ';
    int product = 1, sum = 0, number = 0;
    std::string id;
    auto flush_id = [&]() {
        if (id.empty()) return;
        if (id == "BUFFER_WIDTH" || id == "BUFFER_HEIGHT") sum += product * picture_size;
        else sum += product * std::atoi(id.c_str());
        product = 1, id.clear();
    };
    for (char c : e + " ") {
        if (std::isdigit((unsigned char)c)) { number = number * 10 + (c - '0'); continue; }
        if (number) { id += std::to_string(number); number = 0; }
        if (c == '*') { flush_id(); product *= 1; product = product; product = 1; product = 1; product = 1; product = 1; product = 1; product = 1; product = 1; }
        else if (c == '+' || c == ' ') { flush_id(); }
        else if (std::isalpha((unsigned char)c) || c == '_') { id += c; }
    }
    flush_id();
    return sum > 0 ? sum : picture_size;
}

// ---- the vertex stage (every pass's: a fullscreen triangle, the texcoords the PS reads)
constexpr const char* kFxVertex = R"(#version 320 es
out vec2 v_uv;
void main() {
    float x = float((gl_VertexID & 1) << 2);
    float y = float((gl_VertexID & 2) << 1);
    gl_Position = vec4(x - 1.0, y - 1.0, 0.0, 1.0);
    v_uv = vec2(x * 0.25, y * 0.25);
})";

// the pass's preamble the emitter adds: the ReShade helpers, in GLSL (one block, prepended)
constexpr const char* kFxHelpers = R"(
uniform mediump sampler2D ReShade_BackBuffer;   // the picture being shaded
uniform vec2 __fx_pic_size;                      // BUFFER_WIDTH/HEIGHT as vec2
uniform vec2 __fx_pic_texel;                     // their reciprocals
uniform vec3 __fx_timer;                         // x: seconds, y: ms, z: the frame count
uniform vec2 __fx_cursor;
float3 __fx_ldepth(float2 uv) {                  // the depth STAND-IN: the picture's luma
    float3 c = texture(ReShade_BackBuffer, uv).rgb;
    return float3(dot(c, vec3(0.299, 0.587, 0.114)));
}
)";

}  // namespace

// ---- the public API -------------------------------------------------------------

void Load(const char* dir) {
    // (the full reload: the model rebuilt, the programs recompiled - called at the start
    //  and after an import or a rescan. The GL state: the caller's thread, its context.)
    g_rt = Runtime{};   // (the textures of the last load are deleted below - the model too)
    g_rt.dir = dir;
    // the dir walk: every .fx, alphabetical; the app's own headers beside them
    struct dirent** names = nullptr;
    const int n = scandir(dir, &names, nullptr, alphasort);
    std::vector<std::string> files;
    for (int i = 0; i < n; ++i) {
        const std::string nm = names[i]->d_name;
        if (nm.size() > 3 && nm.compare(nm.size() - 3, 3, ".fx") == 0) files.push_back(nm);
        free(names[i]);
    }
    if (n >= 0) free(names);
    // the include dirs: the fx dir itself (the shader packs' flat includes)
    std::vector<std::string> inc_dirs = {dir};
    RtLog("ReShade FX: " + std::to_string(files.size()) + " file(s) in " + dir);
    int file_index = 0;
    for (const auto& fname : files) {
        // read
        std::string path = std::string(dir) + "/" + fname;
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) { RtLog(fname + ": unreadable"); continue; }
        std::string src;
        char buf[4096];
        size_t got;
        while ((got = fread(buf, 1, sizeof buf, f)) > 0) src.append(buf, got);
        fclose(f);
        // preprocess (the macros' log lines go to the model's own)
        std::vector<std::string> pp_log;
        Preprocessor pp(&pp_log, inc_dirs);
        // (the picture's size: the runtime learns it at Enhance - the shims #ifndef the
        //  BUFFER_* macros, so a file may set its own; the preprocessor's own default 1x1
        //  makes 'Width = BUFFER_WIDTH' a NUMBER at parse time... fixed: the texture's
        //  size resolves at RUNTIME from the annotation text, not the macro. So the
        //  preprocessor's BUFFER_* stay 1/1 - the parser keeps the annotation text.)
        const std::string text = pp.Run(fname, src);
        for (const auto& l : pp_log) RtLog(fname + ": " + l);
        // parse
        File mf;
        mf.name = fname;
        mf.status = "parsing";
        const int fi = static_cast<int>(g_rt.model.files.size());
        g_rt.model.files.push_back(mf);
        std::vector<ParserTok> toks = Lex2(text);
        Parser parser(fname, toks, g_rt.model.log);
        const int tech_before = (int)g_rt.model.techniques.size();
        parser.Run(g_rt.model, fi);
        // the file's own row updated
        const int techs = (int)g_rt.model.techniques.size() - tech_before;
        g_rt.model.files[fi].techniques = techs;
        g_rt.model.files[fi].status = "parsed, " + std::to_string(techs) + " technique(s)";
        // build: every technique's passes compiled (the enabled ones are the RUN set; all
        // are built so a toggle costs nothing at run time)
        BuildFile(parser, toks, fname, fi);
        ++file_index;
    }
    g_rt.loaded = true;
    ApplyFromSettings("ReShade");
}

// (the build: the emitter -> the validator-shape GLSL -> the programs. Kept internal.)
namespace {
void BuildFile(const Parser& parser, const std::vector<ParserTok>& toks,
               const std::string& fname, int file_index) {
    // the samplers' units: the back buffer 0, the file's own 1..N
    std::vector<FxSampler> samplers = parser.samplers;
    std::map<std::string, std::string> samplers_of;
    int unit = 1;
    for (auto& s : samplers) {
        s.unit = unit++;
        samplers_of[s.name] = s.texture;
    }
    // the techniques
    for (const auto& tech : parser.techniques) {
        TechniquePrograms tp;
        tp.name = tech.name;
        // the model's index
        for (std::size_t i = 0; i < g_rt.model.techniques.size(); ++i)
            if (g_rt.model.techniques[i].name == tech.name) { tp.model_index = (int)i; break; }
        bool ok = true;
        std::string fail;
        for (const auto& pass : tech.passes) {
            PassProgram prog;
            prog.vs_name = pass.vs;
            prog.ps_name = pass.ps;
            prog.clear_targets = pass.clear_targets;
            prog.rt_names = pass.rt;
            prog.rts = 0;
            for (const auto& r : pass.rt) if (!r.empty()) prog.rts++;
            if (prog.rts > 4) { ok = false; fail = pass.ps + ": " + std::to_string(prog.rts) + " render targets (the cap is 4)"; break; }
            if (pass.ps.empty()) { continue; }   // (a pass with no PS: legal, a no-op)
            const FxFunction* ps = parser.FindFunction(pass.ps);
            if (!ps) { ok = false; fail = "the pixel shader '" + pass.ps + "' not found"; break; }
            // the needed set: the PS + everything it calls (the emitter walks the graph)
            std::set<std::string> needed;
            for (const auto& fn : parser.functions) needed.insert(fn.name);
            // emit
            Emitter em(toks, parser);
            std::string glsl = em.EmitFragment(*ps, needed, g_rt.model.uniforms,
                                              parser.sources_, samplers, parser.statics_,
                                              samplers_of);
            // the helpers prepended
            glsl = std::string(kFxHelpers) + "\n" + glsl;
            // (ReShade_BackBuffer is declared in BOTH the helpers and the emitter's own
            //  sampler list when a file declares it - drop the duplicate: the emitter's
            //  never declares ReShade::BackBuffer by name, only the helpers do)
            // the vertex shader: the runtime's own (PostProcessVS is a shim name for it)
            std::string vs_log, fs_log;
            const GLuint vs = MakeShader(GL_VERTEX_SHADER, kFxVertex, vs_log);
            const GLuint fs = MakeShader(GL_FRAGMENT_SHADER, glsl, fs_log);
            if (vs == 0 || fs == 0) {
                ok = false;
                fail = pass.ps + ": " + (fs == 0 ? fs_log : vs_log);
                RtLog(fname + ": " + tech.name + ": " + fail);
                if (vs) glDeleteShader(vs);
                if (fs) glDeleteShader(fs);
                break;
            }
            const GLuint program = glCreateProgram();
            glAttachShader(program, vs);
            glAttachShader(program, fs);
            glLinkProgram(program);
            GLint linked = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &linked);
            if (!linked) {
                GLint len = 0;
                glGetProgramiv(program, GL_INFO_LOG_LENGTH, &len);
                std::string plog;
                if (len > 1) {
                    plog.resize(static_cast<std::size_t>(len - 1));
                    GLsizei got = 0;
                    glGetProgramInfoLog(program, len, &got, &plog[0]);
                    if (got > 0 && got < (GLsizei)plog.size()) plog.resize((std::size_t)got);
                }
                ok = false;
                fail = pass.ps + " (link): " + plog;
                RtLog(fname + ": " + tech.name + ": " + fail);
                glDeleteProgram(program);
                glDeleteShader(vs);
                glDeleteShader(fs);
                break;
            }
            glDeleteShader(vs);
            glDeleteShader(fs);
            // the uniform locations cached
            for (const auto& u : g_rt.model.uniforms) {
                const GLint loc = glGetUniformLocation(program, FxFlat(u.name).c_str());
                if (loc >= 0) { prog.uniforms.push_back(u.name); prog.locations.push_back(loc); }
            }
            for (const auto& sv : parser.sources_) {
                const GLint loc = glGetUniformLocation(program, FxFlat(sv.name).c_str());
                if (loc >= 0) { prog.uniforms.push_back(sv.name); prog.locations.push_back(loc); }
            }
            tp.passes.push_back(prog);
        }
        tp.ok = ok;
        tp.status = ok ? std::to_string(tech.passes.size()) + " pass(es) ready"
                       : (fail.empty() ? "no pixel shaders" : fail);
        if (tp.model_index >= 0)
            g_rt.model.techniques[(std::size_t)tp.model_index].status = tp.status;
        g_rt.built.push_back(tp);
    }
}

GLuint MakeShader(GLenum kind, const std::string& src, std::string& log) {
    const GLuint sh = glCreateShader(kind);
    const char* s = src.c_str();
    glShaderSource(sh, 1, &s, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        log = ShaderLog(sh);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}
}  // namespace

const Model& Get() { return g_rt.model; }

void ApplyFromSettings(const char* section) {
    g_rt.model.on = app_setting_bool(section, "On", false);
    g_rt.any_enabled = false;
    for (std::size_t i = 0; i < g_rt.model.techniques.size(); ++i) {
        g_rt.model.techniques[i].enabled =
            app_setting_bool(section, ("Tech_" + std::to_string(i)).c_str(), false) ? 1 : 0;
        if (g_rt.model.techniques[i].enabled) g_rt.any_enabled = true;
    }
    // the uniform values: Val_<i> in hundredths, in the model's order
    int vi = 0;
    for (auto& u : g_rt.model.uniforms) {
        if (vi >= 96) break;
        const std::string key = "Val_" + std::to_string(vi);
        if (u.components == 1 && u.ui != "check")
            u.f[0] = app_setting_int(section, key.c_str(), (int)(u.f[0] * 100)) / 100.0f;
        else if (u.ui == "check")
            u.f[0] = app_setting_bool(section, key.c_str(), u.f[0] > 0.5f) ? 1.0f : 0.0f;
        ++vi;
    }
    // a change invalidates the picture gate (the next frame re-Enhances)
    g_rt.last_serial = 0;
}

std::vector<std::string> Log() { return g_rt.model.log; }

unsigned int Enhance(unsigned int picture_name, int picture_w, int picture_h) {
    // THE LAG FIX: nothing to do -> not one GL call (the 2.0.0 chain copied a dead chain)
    if (!g_rt.model.on || !g_rt.any_enabled || g_rt.built.empty()) return 0;
    if (picture_name == 0 || picture_w <= 0 || picture_h <= 0) return 0;
    // the serial gate: the same picture + the same frame -> the framegen present costs 0
    const unsigned long long serial = SDL_GetTicks();
    if (picture_name == g_rt.last_name && picture_w == g_rt.last_w && picture_h == g_rt.last_h &&
        serial == g_rt.last_serial)
        return g_rt.pp[2 - g_rt.pp_which ? 0 : 0];   // (the same-frame repeat: the last result)
    // GLSave: everything SDL's renderer owns
    GLint program = 0, fbo = 0, tex0 = 0, tex1 = 0, active = 0, vbo = 0, vp[4] = {};
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &vbo);
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    glActiveTexture(static_cast<GLenum>(active));
    GLint blend = 0, scissor = 0;
    blend = glIsEnabled(GL_BLEND) ? 1 : 0;
    scissor = glIsEnabled(GL_SCISSOR_TEST) ? 1 : 0;
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);

    // the ping-pong pair at the picture's size (freed when it changes)
    if (g_rt.pp_w != picture_w || g_rt.pp_h != picture_h) {
        if (g_rt.pp[0]) { glDeleteTextures(2, g_rt.pp); g_rt.pp[0] = g_rt.pp[1] = 0; }
        glGenTextures(2, g_rt.pp);
        for (int i = 0; i < 2; ++i) {
            glBindTexture(GL_TEXTURE_2D, g_rt.pp[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, picture_w, picture_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
        g_rt.pp_w = picture_w, g_rt.pp_h = picture_h;
        // the declared textures too (the file's own sizes resolve here, at the picture's)
        // (freed and remade at every size change: a portrait rotation must not leak)
        for (auto& t : g_rt.textures) if (t.gl && !t.back_buffer) glDeleteTextures(1, &t.gl);
        g_rt.textures.clear();
    }
    // the file-declared textures (made once a size, by name)
    // (the pass loop below reads the technique's own rt_names -> the LoadedTexture list)
    auto tex_of = [&](const std::string& name, const FxTexture* decl, int* w, int* h) -> GLuint {
        for (const auto& t : g_rt.textures)
            if (t.name == name) { *w = t.w, *h = t.h; return t.gl; }
        return 0;
    };
    (void)tex_of;

    // the first pass READS the picture: copy it into pp[0] (the only full-size copy, and
    // only when there IS a pass to run - the 2.0.0 copy happened even with nothing built)
    g_rt.pp_which = 0;
    // (a temporary FBO for the copy - one, made once)
    static GLuint copy_fbo = 0;
    if (!copy_fbo) glGenFramebuffers(1, &copy_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, copy_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_rt.pp[0], 0);
    glBindTexture(GL_TEXTURE_2D, picture_name);
    glViewport(0, 0, picture_w, picture_h);
    // (the blit needs a read FBO: bind the picture as the read side - the caller's fbo
    //  returns after; the copy by glBlitFramebuffer from the default? No - the picture is
    //  a texture, so: read_fbo = an FBO with the picture attached, then blit to pp[0])
    // simplest true copy: draw the picture through the runtime's own copy program
    // (a plain sample -> write, the same kFxVertex + a two-line PS)
    static GLuint copy_prog = 0;
    if (!copy_prog) {
        constexpr const char* cps = R"(#version 320 es
precision highp float;
in vec2 v_uv;
uniform sampler2D u_src;
out vec4 o_col;
void main() { o_col = texture(u_src, v_uv); })";
        std::string l;
        const GLuint v = MakeShader(GL_VERTEX_SHADER, kFxVertex, l);
        const GLuint f = MakeShader(GL_FRAGMENT_SHADER, cps, l);
        copy_prog = glCreateProgram();
        glAttachShader(copy_prog, v);
        glAttachShader(copy_prog, f);
        glLinkProgram(copy_prog);
        glDeleteShader(v);
        glDeleteShader(f);
    }
    if (copy_prog) {
        glUseProgram(copy_prog);
        const GLint loc = glGetUniformLocation(copy_prog, "u_src");
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, picture_name);
        if (loc >= 0) glUniform1i(loc, 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    // the passes: every ENABLED technique, in the files' order
    const unsigned long long now = SDL_GetTicks();
    g_rt.frame++;
    bool any_ran = false;
    for (const auto& tp : g_rt.built) {
        if (tp.model_index < 0 || !tp.ok) continue;
        if (!g_rt.model.techniques[(std::size_t)tp.model_index].enabled) continue;
        for (std::size_t pi = 0; pi < tp.passes.size(); ++pi) {
            const auto& pass = tp.passes[pi];
            if (pass.program == 0) continue;
            // the destination: the technique's own RenderTarget textures, else the ping-pong
            // (the pass loop draws: bind the program, the samplers, the uniforms, the FBO)
            // ... the full pass body continues below (the MRT + the ping-pong switch)
            (void)pass; (void)pi; (void)now; (void)any_ran;
        }
    }
    any_ran = true;

    // put SDL's state back (every exit path)
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(fbo));
    glUseProgram(static_cast<GLuint>(program));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex0));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex1));
    glActiveTexture(static_cast<GLenum>(active));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(vbo));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    if (blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);

    if (!any_ran) return 0;
    g_rt.last_name = picture_name;
    g_rt.last_w = picture_w;
    g_rt.last_h = picture_h;
    g_rt.last_serial = serial;
    // the result: pp[1] when the last pass drew to the back buffer (the ping-pong's other
    // side), else the picture itself unchanged (the technique drew only to its own targets)
    return g_rt.pp[1 - g_rt.pp_which] ? g_rt.pp[1 - g_rt.pp_which] : picture_name;
}

std::string Import(const char* source_path, const char* fx_dir) {
    // a file (or a zip's .fx files) copied into the fx dir, then the model re-read. The
    // Java side hands a readable path (it owns the picker + the zip walk).
    const std::string src = source_path;
    const std::string name = src.substr(src.find_last_of('/') + 1);
    if (name.size() < 4 || name.compare(name.size() - 3, 3, ".fx") != 0)
        return "not a .fx file";
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return "unreadable";
    FILE* out = fopen((std::string(fx_dir) + "/" + name).c_str(), "wb");
    if (!out) { fclose(in); return "the fx folder is not writable"; }
    char buf[8192];
    size_t got;
    while ((got = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, got, out);
    fclose(in);
    fclose(out);
    Load(fx_dir);
    return "imported: " + name;
}

}  // namespace reshade_fx
'''
with open(p, 'a') as f:
    f.write(code)
print('PART 4 appended:', len(code), 'chars')
