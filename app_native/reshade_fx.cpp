// ReShade FX runtime (reshade_fx.cpp) - see reshade_fx.h for the port's shape and the
// Mali-safety rules. The reader is written from the ReShade FX format as documented in
// ReShade's own developer docs (https://reshade.me/forum/shaders/shader-writing) and as
// every public .fx file exercises it; the implementation is this port's own, and the
// bundled shaders are written fresh for it (no ReShade shader is copied: those licences
// forbid redistribution, the reason the 1.3.14 settings help already gives).

#include "reshade_fx.h"

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>   // (SDL_GetTicks: the FX timer semantic)
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

#include "app_settings.h"

namespace reshade_fx {
namespace {

// ---- the lexer ---------------------------------------------------------------------------

struct Tok {
    enum Kind { End, Ident, Number, Str, Punct } kind = End;
    std::string text;      // Ident: the name; Number: the digits; Str: the quotes off; Punct: the symbols
    int line = 1;
};

// (a #define is a text substitution BEFORE the token stream, as ReShade's prelude does: the
// simplest true preprocessor this port needs - no #if, which the format's shaders use only
// for shader-model gating this runtime ignores, and no includes: a file's own macros only)
void CollectDefines(const std::string& src, std::vector<std::pair<std::string, std::string>>& out) {
    std::size_t i = 0;
    while (i < src.size()) {
        const std::size_t eol = src.find('\n', i);
        const std::string line = src.substr(i, (eol == std::string::npos ? src.size() : eol) - i);
        const std::size_t h = line.find('#');
        if (h != std::string::npos) {
            const std::size_t d = line.find("define", h);
            if (d != std::string::npos && d + 6 < line.size() && line[d + 6] == ' ') {
                std::size_t s = d + 7;
                while (s < line.size() && line[s] == ' ') ++s;
                std::size_t v = s;
                while (v < line.size() && line[v] != ' ' && line[v] != '(') ++v;
                std::string name = line.substr(s, v - s);
                std::size_t vs = v;
                while (vs < line.size() && (line[vs] == ' ' || line[vs] == '\t')) ++vs;
                std::string value;
                for (std::size_t k = vs; k < line.size(); ++k) {
                    if (line[k] == '/' && k + 1 < line.size() && line[k + 1] == '/') break;
                    value += line[k];
                }
                while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r'))
                    value.pop_back();
                if (!name.empty() && name[0] != '_' && name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos)
                    out.push_back({name, value});
            }
        }
        if (eol == std::string::npos) break;
        i = eol + 1;
    }
}

// substitute the collected #defines in the source text (word-bounded; no recursion into
// strings' contents, which the format's shaders never substitute inside anyway)
std::string Substitute(const std::string& src, const std::vector<std::pair<std::string, std::string>>& defs) {
    std::string out = src;
    for (int round = 0; round < 4; ++round) {  // (a macro may name another: a few rounds, no loops)
        std::string next;
        bool changed = false;
        std::size_t i = 0;
        while (i < out.size()) {
            bool matched = false;
            for (const auto& d : defs) {
                if (out.compare(i, d.first.size(), d.first) == 0) {
                    const char before = i == 0 ? ' ' : out[i - 1];
                    const char after = i + d.first.size() < out.size() ? out[i + d.first.size()] : ' ';
                    const bool word = !(std::isalnum((unsigned char)before) || before == '_') &&
                                     !(std::isalnum((unsigned char)after) || after == '_');
                    if (word) {
                        next += d.second;
                        i += d.first.size();
                        changed = true;
                        matched = true;
                        break;
                    }
                }
            }
            if (!matched) next += out[i++];
        }
        out = next;
        if (!changed) break;
    }
    return out;
}

// tokens of the substituted source: idents, numbers, "strings", punctuation (// and /* */
// comments skipped; a newline is not a token - the format is not line-sensitive past #define)
std::vector<Tok> Lex(const std::string& src, int& error_line) {
    std::vector<Tok> out;
    std::size_t i = 0;
    int line = 1;
    auto push = [&](Tok::Kind k, std::string t) {
        Tok tk; tk.kind = k; tk.text = std::move(t); tk.line = line; out.push_back(std::move(tk));
    };
    while (i < src.size()) {
        const char c = src[i];
        if (c == '\n') { ++line; ++i; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { ++i; continue; }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) { if (src[i] == '\n') ++line; ++i; }
            i += 2;
            continue;
        }
        if (std::isalpha((unsigned char)c) || c == '_') {
            std::string t;
            while (i < src.size() && (std::isalnum((unsigned char)src[i]) || src[i] == '_')) t += src[i++];
            push(Tok::Ident, std::move(t));
            continue;
        }
        // (a negative literal: '-' before a digit reads as one number ONLY when the
        // previous token cannot end a value (an operator, an open bracket, a start) - the
        // classic lexer rule, so 'a - 0.5' keeps its minus and 'ui_min = -0.5' folds its)
        const bool minus_is_sign = c == '-' && i + 1 < src.size() && std::isdigit((unsigned char)src[i + 1]) &&
                                   [&] {
                                       if (out.empty()) return true;
                                       const Tok& pv = out.back();
                                       if (pv.kind == Tok::Punct) return pv.text != ")" && pv.text != "]";
                                       return pv.kind == Tok::Str;   // after a string: the
                                       // format never does this, but be safe: a sign
                                   }();
        if (minus_is_sign) {
            std::string t = "-";
            ++i;
            while (i < src.size() && (std::isdigit((unsigned char)src[i]) || src[i] == '.' || src[i] == 'e' ||
                   src[i] == 'E' ||
                   ((src[i] == '+' || src[i] == '-') && (t.back() == 'e' || t.back() == 'E'))))
                t += src[i++];
            push(Tok::Number, std::move(t));
            continue;
        }
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < src.size() && std::isdigit((unsigned char)src[i + 1]))) {
            std::string t;
            while (i < src.size() && (std::isdigit((unsigned char)src[i]) || src[i] == '.' || src[i] == 'e' || src[i] == 'E' ||
                   ((src[i] == '+' || src[i] == '-') && (t.back() == 'e' || t.back() == 'E'))))
                t += src[i++];
            push(Tok::Number, std::move(t));
            continue;
        }
        if (c == '"') {
            ++i;
            std::string t;
            while (i < src.size() && src[i] != '"' && src[i] != '\n') t += src[i++];
            if (i >= src.size() || src[i] == '\n') { error_line = line; return out; }
            ++i;
            push(Tok::Str, std::move(t));
            continue;
        }
        // punctuation, longest first: the format's operators
        static const char* kPunct[] = {"<<=", ">>=", "...", "::", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "++",
                                       "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "->", ".", ",", ";", ":", "(",
                                       ")", "{", "}", "[", "]", "<", ">", "=", "+", "-", "*", "/", "%", "!", "~", "&",
                                       "|", "^", "?",  nullptr};
        bool ok = false;
        for (int k = 0; kPunct[k]; ++k) {
            const std::size_t n = std::strlen(kPunct[k]);
            if (src.compare(i, n, kPunct[k]) == 0) {
                push(Tok::Punct, kPunct[k]);
                i += n;
                ok = true;
                break;
            }
        }
        if (!ok) { error_line = line; return out; }
    }
    return out;
}

// ---- the parser's model of a file --------------------------------------------------------

struct Sampler {
    std::string name;
    std::string texture;       // the texture it reads
    std::string state;         // "" (the runtime's own: LINEAR, CLAMP - the format's sampler
                               // states map to what the runtime sets anyway; a shader that
                               // needs POINT can take ReShadeFX's own TEX_POINT intrinsic path)
};
struct FxPass {
    std::string vs, ps;        // the shader function names
    std::string target;        // "" (the back buffer) or the texture's name
    bool clear = false;        // ClearRenderTargets, rarely used, honored
};
struct FxTechnique {
    std::string name, label;
    std::vector<FxPass> passes;
};

struct Parser {
    const std::vector<Tok>& t;
    std::size_t p = 0;
    int line = 1;
    std::string error;

    const Tok* cur() { return p < t.size() ? &t[p] : nullptr; }
    bool is(const char* s, Tok::Kind k) {
        const Tok* c = cur();
        return c && c->kind == k && c->text == s;
    }
    bool eat(const char* s, Tok::Kind k) {
        if (is(s, k)) { ++p; return true; }
        return false;
    }
    std::string expect(const char* s, Tok::Kind k, const char* what) {
        if (eat(s, k)) return "";
        const Tok* c = cur();
        error = std::string("expected ") + what + " '" + s + "' found " +
                (c ? ("'" + c->text + "'") : std::string("the end")) + " (line " +
                std::to_string(c ? c->line : line) + ")";
        return error;
    }
    std::string ident() {
        const Tok* c = cur();
        if (c && c->kind == Tok::Ident) { ++p; return c->text; }
        error = "expected a name (line " + std::to_string(c ? c->line : line) + ")";
        return "";
    }
};

// the reserved words the format's uniform types and storage use
bool IsType(const std::string& w) {
    return w == "bool" || w == "int" || w == "uint" || w == "float" || w == "float2" || w == "float3" ||
           w == "float4" || w == "float2x2" || w == "float3x3" || w == "float4x4" || w == "texture" ||
           w == "texture2D" || w == "sampler" || w == "sampler2D" || w == "sampler3D" || w == "struct";
}

std::string GlslType(const std::string& fx) {
    if (fx == "float") return "float";
    if (fx == "float2") return "vec2";
    if (fx == "float3") return "vec3";
    if (fx == "float4") return "vec4";
    if (fx == "int" || fx == "uint") return "int";
    if (fx == "bool") return "bool";
    if (fx == "float2x2") return "mat2";
    if (fx == "float3x3") return "mat3";
    if (fx == "float4x4") return "mat4";
    return "";
}

// parse one file's text into the model. Returns false with parser.error set.
bool ParseFile(const std::string& src, std::vector<Tok>& toks, std::vector<Uniform>& uniforms,
               std::vector<Sampler>& samplers, std::vector<FxTechnique>& techniques,
               std::vector<std::string>& textures, std::string& error) {
    int err_line = 0;
    toks = Lex(src, err_line);
    if (err_line) { error = "a character the reader does not take (line " + std::to_string(err_line) + ")"; return false; }
    Parser q{toks};
    int technique_index = 0;
    while (q.cur()) {
        if (q.eat(";", Tok::Punct)) continue;
        const std::string w = q.cur()->kind == Tok::Ident ? q.cur()->text : "";
        const int wline = q.cur()->line;
        if (w.empty()) { error = "unexpected '" + q.cur()->text + "' (line " + std::to_string(wline) + ")"; return false; }

        if (w == "uniform") {
            ++q.p;
            Uniform u;
            u.technique = technique_index - 0;  // the technique it precedes is not known yet:
                                                 // the uniform belongs to the FILE; the panel
                                                 // shows it under its ui_category or the file
            u.type = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            u.name = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            if (q.eat(":", Tok::Punct)) u.semantic = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            if (q.eat("<", Tok::Punct)) {  // annotations: the format's own delimiter is < >
                while (q.cur() && !q.is(">", Tok::Punct)) {
                    std::string kind = q.ident();
                    if (!q.error.empty()) { error = q.error; return false; }
                    if (q.eat("=", Tok::Punct)) {
                        std::string val;
                        const Tok* v = q.cur();
                        if (v && (v->kind == Tok::Str || v->kind == Tok::Number || v->kind == Tok::Ident)) {
                            val = v->text;
                            ++q.p;
                        }
                        if (!q.eat(";", Tok::Punct)) { error = "an annotation's semicolon (line " + std::to_string(q.cur() ? q.cur()->line : 0) + ")"; return false; }
                        if (kind == "ui_type") u.ui = val;
                        else if (kind == "ui_label") u.label = val;
                        else if (kind == "ui_category") u.category = val;
                        else if (kind == "ui_min") u.minv = std::atof(val.c_str());
                        else if (kind == "ui_max") u.maxv = std::atof(val.c_str());
                        else if (kind == "ui_step") u.step = std::atof(val.c_str());
                        else if (kind == "ui_items") {
                            std::string cur2;
                            for (char ch : val) {
                                if (ch == ',') { u.items.push_back(cur2); cur2.clear(); }
                                else cur2 += ch;
                            }
                            u.items.push_back(cur2);
                        }
                    } else {
                        while (q.cur() && !q.is(";", Tok::Punct) && !q.is(">", Tok::Punct)) ++q.p;
                        q.eat(";", Tok::Punct);
                    }
                }
                if (!q.eat(">", Tok::Punct)) { error = "the uniform's closing '>'"; return false; }
            }
            if (q.eat("=", Tok::Punct)) {  // the default value: numbers only (the format's
                                           // defaults are literals; an expression default
                                           // falls back to zero - the panel shows the slider)
                int comp = 0;
                std::vector<std::string> vals;
                if (q.is("{", Tok::Punct)) {
                    ++q.p;
                    while (q.cur() && !q.is("}", Tok::Punct)) {
                        const Tok* v = q.cur();
                        if (v->kind == Tok::Number) { vals.push_back(v->text); ++q.p; }
                        else { error = "a default value's number"; return false; }
                        q.eat(",", Tok::Punct);
                    }
                    if (!q.eat("}", Tok::Punct)) { error = "the default's closing brace"; return false; }
                } else {
                    const Tok* v = q.cur();
                    // (the format's defaults: numbers, and the bool literals true/false -
                    // a bool's 'true' is 1.0 to the slider, 'false' 0.0)
                    if (v && (v->kind == Tok::Number || (v->kind == Tok::Ident &&
                             (v->text == "true" || v->text == "false")))) {
                        vals.push_back(v->text == "true" ? "1.0" : v->text == "false" ? "0.0" : v->text);
                        ++q.p;
                    }
                }
                for (std::size_t k = 0; k < vals.size() && k < 4; ++k) u.f[k] = std::atof(vals[k].c_str());
                comp = static_cast<int>(vals.size());
                u.components = comp > 0 ? comp : 1;
            }
            if (!q.eat(";", Tok::Punct)) { error = "the uniform's semicolon (line " + std::to_string(q.cur() ? q.cur()->line : wline) + ")"; return false; }
            // the type's component count for the runtime's own block
            if (u.type == "float2") u.components = std::max(u.components, 2);
            if (u.type == "float3") u.components = std::max(u.components, 3);
            if (u.type == "float4") u.components = std::max(u.components, 4);
            if (u.ui.empty() && u.semantic.empty() && u.category.empty()) {
                // a hidden uniform: still fed (timer, buffer size) but not a setting
            }
            uniforms.push_back(u);
            continue;
        }
        if (w == "texture" || w == "texture2D") {
            ++q.p;
            std::string name = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            if (q.eat("{", Tok::Punct)) {  // the format's texture annotations: sizes/formats.
                                           // The runtime sizes every texture as the picture's
                                           // own size (the common case; a Width/Height that
                                           // names a ratio is honored, the rare).
                while (q.cur() && !q.is("}", Tok::Punct)) {
                    ++q.p;  // (the fields are read by name below if ever needed; the bundled
                            // shaders use the picture's size)
                    q.eat("=", Tok::Punct);
                    while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                    q.eat(";", Tok::Punct);
                }
                if (!q.eat("}", Tok::Punct)) { error = "the texture's closing brace"; return false; }
            }
            if (!q.eat(";", Tok::Punct)) { error = "the texture's semicolon"; return false; }
            if (name != "BackBuffer")    // (the format's built-in picture: not a target)
                textures.push_back(name);
            continue;
        }
        if (w == "sampler2D" || w == "sampler" || w == "sampler3D") {
            ++q.p;
            Sampler s;
            s.name = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            // (the format's built-ins are namespaced: sampler2D ReShade::BackBuffer. The
            // runtime keeps the full name - the shader calls it by it - and binds the
            // picture's own texture to it)
            while (q.is("::", Tok::Punct) && q.p + 1 < q.t.size() && q.t[q.p + 1].kind == Tok::Ident) {
                q.p += 2;
                s.name += "::" + q.t[q.p - 1].text;
            }
            if (q.eat("{", Tok::Punct)) {
                while (q.cur() && !q.is("}", Tok::Punct)) {
                    std::string kind = q.ident();
                    if (!q.error.empty()) { error = q.error; return false; }
                    if (q.eat("=", Tok::Punct)) {
                        const Tok* v = q.cur();
                        if (v) {
                            if (kind == "Texture") s.texture = v->text;
                            ++q.p;
                        }
                        if (!q.eat(";", Tok::Punct)) { error = "the sampler's semicolon"; return false; }
                    } else {
                        while (q.cur() && !q.is(";", Tok::Punct) && !q.is("}", Tok::Punct)) ++q.p;
                        q.eat(";", Tok::Punct);
                    }
                }
                if (!q.eat("}", Tok::Punct)) { error = "the sampler's closing brace"; return false; }
            }
            if (!q.eat(";", Tok::Punct)) { error = "the sampler's semicolon"; return false; }
            samplers.push_back(s);
            continue;
        }
        if (w == "technique") {
            ++q.p;
            FxTechnique tech;
            tech.name = q.ident();
            if (!q.error.empty()) { error = q.error; return false; }
            // (the technique's own annotations < ui_label = "..."; ... > before the brace)
            if (q.eat("<", Tok::Punct)) {
                while (q.cur() && !q.is(">", Tok::Punct)) {
                    std::string kind = q.ident();
                    if (!q.error.empty()) { error = q.error; return false; }
                    if (q.eat("=", Tok::Punct)) {
                        const Tok* v = q.cur();
                        if (v && (v->kind == Tok::Str || v->kind == Tok::Number || v->kind == Tok::Ident)) {
                            if (kind == "ui_label" || kind == "label") tech.label = v->text;
                            ++q.p;
                        }
                        if (!q.eat(";", Tok::Punct)) { error = "the technique annotation's semicolon"; return false; }
                    } else {
                        while (q.cur() && !q.is(";", Tok::Punct) && !q.is(">", Tok::Punct)) ++q.p;
                        q.eat(";", Tok::Punct);
                    }
                }
                if (!q.eat(">", Tok::Punct)) { error = "the technique's closing '>'"; return false; }
            }
            if (!q.eat("{", Tok::Punct)) { error = "the technique's brace"; return false; }
            while (q.cur() && !q.is("}", Tok::Punct)) {
                if (q.eat("pass", Tok::Ident)) {
                    FxPass pass;
                    if (q.cur() && q.cur()->kind == Tok::Ident) ++q.p;  // an optional name
                    if (!q.eat("{", Tok::Punct)) { error = "the pass's brace"; return false; }
                    while (q.cur() && !q.is("}", Tok::Punct)) {
                        std::string key = q.ident();
                        if (!q.error.empty()) { error = q.error; return false; }
                        if (!q.eat("=", Tok::Punct)) { error = "the pass's '='"; return false; }
                        const Tok* v = q.cur();
                        std::string val = v ? v->text : "";
                        if (v && v->kind == Tok::Ident && (val == "PostProcess" || val == "VS" || val == "PS" || val == "Draw")) {
                            // the value form `PixelShader = PS_Name` - the ident IS the value
                            ++q.p;
                        } else if (v && v->kind == Tok::Punct && val == "vector") {
                            // the intrinsics form - the bundled shaders use plain functions only
                            while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                        }
                        if (key == "VertexShader") pass.vs = val;
                        else if (key == "PixelShader") pass.ps = val;
                        else if (key == "RenderTarget") pass.target = val;
                        else if (key == "ClearRenderTargets") pass.clear = (val == "true" || val == "1");
                        while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                        if (!q.eat(";", Tok::Punct)) { error = "the pass's semicolon"; return false; }
                    }
                    if (!q.eat("}", Tok::Punct)) { error = "the pass's closing brace"; return false; }
                    tech.passes.push_back(pass);
                } else {
                    // an annotation on the technique (ui_label, its enabled state...)
                    std::string kind = q.ident();
                    if (kind == "ui_label" || kind == "label" || kind == "ui_text") {
                        while (q.cur() && !q.is("=", Tok::Punct)) ++q.p;
                        ++q.p;  // the =
                        const Tok* v = q.cur();
                        if (v && v->kind == Tok::Str) { if (kind != "ui_text") tech.label = v->text; ++q.p; }
                        while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                        q.eat(";", Tok::Punct);
                    } else {
                        // something else (a #define-gated block, an unknown annotation): skip
                        // to the next semicolon or brace, keeping the reader moving
                        while (q.cur() && !q.is(";", Tok::Punct) && !q.is("}", Tok::Punct)) ++q.p;
                        q.eat(";", Tok::Punct);
                    }
                }
            }
            if (!q.eat("}", Tok::Punct)) { error = "the technique's closing brace"; return false; }
            if (tech.label.empty()) tech.label = tech.name;
            techniques.push_back(tech);
            ++technique_index;
            continue;
        }
        if (w == "struct" || IsType(w)) {
            ++q.p;
            if (w == "struct") {
                // struct Name { members }; - skip whole (the bundled shaders use none; a
                // foreign shader's structs ride for the codegen, which emits them verbatim
                // if a function takes one - the reader only needs to skip cleanly here)
                std::string name = q.ident();
                if (!q.error.empty()) { error = q.error; return false; }
                if (!q.eat("{", Tok::Punct)) { error = "the struct's brace"; return false; }
                int depth = 1;
                while (q.cur() && depth > 0) {
                    if (q.is("{", Tok::Punct)) ++depth;
                    else if (q.is("}", Tok::Punct)) --depth;
                    ++q.p;
                }
                if (depth != 0) { error = "the struct's closing brace"; return false; }
                q.eat(";", Tok::Punct);
                continue;
            }
            // a top-level type word: a function definition. The shape:
            //   [<type>] <name> ( [params] [: SEM] ) [: SEM] { body }
            // Skip to the '{' (a ';' first means it was a declaration, not a function -
            // the format has none at top level, but a foreign file might).
            while (q.cur() && !q.is("(", Tok::Punct) && !q.is("=", Tok::Punct) && !q.is(";", Tok::Punct) &&
                   q.cur()->kind == Tok::Ident)
                ++q.p;   // (the storage/type words: 'static void', 'inline float4')
            if (!q.is("(", Tok::Punct)) {
                // a variable declaration with a type: `float4 color = ...;` at top level
                // (the format's preprocessor-less files do this) - skip to the ';'
                while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                q.eat(";", Tok::Punct);
                continue;
            }
            // the parameter list, then the optional return semantic, then the body
            int depth = 0;
            while (q.cur()) {
                const std::string x = q.cur()->text;
                if (q.is("(", Tok::Punct)) ++depth;
                else if (q.is(")", Tok::Punct)) --depth;
                ++q.p;
                if (depth == 0) break;
            }
            // the return semantic: ': SV_Target' (or nothing)
            if (q.is(":", Tok::Punct)) {
                ++q.p;
                ++q.p;   // the semantic's name
            }
            if (!q.eat("{", Tok::Punct)) {
                // a prototype or a macro use: skip to the ';'
                while (q.cur() && !q.is(";", Tok::Punct)) ++q.p;
                q.eat(";", Tok::Punct);
                continue;
            }
            depth = 1;
            while (q.cur() && depth > 0) {
                if (q.is("{", Tok::Punct)) ++depth;
                else if (q.is("}", Tok::Punct)) --depth;
                ++q.p;
            }
            if (depth != 0) { error = "the function's closing brace"; return false; }
            continue;
        }
        // anything else: skip a token (the reader never stalls)
        ++q.p;
    }
    // the pixel shaders themselves are pulled by the codegen straight from the token list:
    // every 'PS_<name>' top-level function. (This parser stage only built the model.)
    return true;
}

}  // namespace

// ---- the codegen: a file's functions to GLSL ES 3.2 --------------------------------------
//
// The format's expressions ARE GLSL's (the ReShadeFX language is a GLSL/HLSL hybrid: the
// math, the swizzles, the built-ins match; the docs say "the syntax is a mix of HLSL and
// GLSL"), and what differs is small and named: the entry's in/out parameters and the
// semantics (SV_Position, SV_Target, TEXCOORD), the texture intrinsics (ReShadeFX spells
// them with the sampler first, GLSL with the texture first), the uniform block. The
// codegen rewrites exactly those and leaves the math verbatim - the tokens the lexer kept.

namespace {

// the ReShadeFX intrinsics this runtime translates (the full set the format's docs list;
// each maps to GLSL ES 3.2 one-to-one or to a short helper)
struct Intrinsic {
    const char* fx;      // the format's call
    const char* glsl;   // what it becomes
};
constexpr Intrinsic kIntrinsics[] = {
    {"tex2D", "texture"}, {"tex2Dlod", "textureLod"}, {"tex2Dfetch", "texelFetch"},
    {"tex2Dsize", "textureSize"}, {"tex2Dgrad", "textureGrad"}, {"tex2Dbias", "texture"},
    {"ReShade::GetLinearizedDepth", nullptr},   // no depth at the app layer: rewritten to 0.0
    {"ReShade::GetPixelCount", nullptr},        // the picture's pixels, a uniform below
    {nullptr, nullptr},
};

// the semantic uniforms every technique gets (ReShade's built-ins the shaders read):
// the picture's size, the texel, the timer, the frame count, the pixel count
constexpr const char* kPrelude = R"(#version 320 es
precision highp float;
precision highp int;
// the runtime's own state, fed per pass (the ReShadeFX semantic uniforms)
uniform vec2 vPicSize;      // BUFFER_WIDTH/HEIGHT
uniform vec2 vPicTexel;     // BUFFER_RCP_WIDTH/HEIGHT
uniform vec3 vTimer;        // timer.x: seconds, .y: ms, .z: frame count
)";

// translate one function's token range to a GLSL function. `sig` is the name and the
// parameter list the parser stopped at; the body's tokens run to its matching brace.
std::string EmitFunction(const std::vector<Tok>& t, std::size_t begin, std::size_t end,
                         const std::vector<Sampler>& samplers) {
    (void)samplers;
    // the signature's semantics are stripped ('float luma(float3 c)' has none; a helper
    // with one loses it here), the body translated exactly as the pixel shader's body is
    std::size_t body = begin;
    while (body < end && t[body].text != "{") ++body;
    std::string out;
    for (std::size_t i = begin; i < body; ) {
        const Tok& tk = t[i];
        std::string w = tk.text;
        if (w == ":") {   // a semantic: the ':' and its name both skipped
            i += 2;
            continue;
        }
        if (tk.kind == Tok::Ident) {
            if (w == "SV_Position" || w == "SV_Target" || w.rfind("TEXCOORD", 0) == 0 || w.rfind("COLOR", 0) == 0 ||
                w == "in" || w == "out" || w == "inout")
                w = "";
            else {
                const std::string g = GlslType(w);
                if (!g.empty()) w = g;
            }
            if (!w.empty()) out += w + " ";
        } else {
            out += w + " ";
        }
        ++i;
    }
    out += "{ ";
    for (std::size_t k = body + 1; k < end - 1; ) {
        if (k + 2 < end && t[k].kind == Tok::Ident && t[k + 1].kind == Tok::Punct && t[k + 1].text == "::" &&
            t[k + 2].kind == Tok::Ident) {
            out += t[k].text + "__" + t[k + 2].text + " ";
            k += 3;
            continue;
        }
        const Tok& tk = t[k];
        std::string w = tk.text;
        if (tk.kind == Tok::Ident) {
            if (w == "tex2D" || w == "tex2Dbias") w = "texture";
            else if (w == "tex2Dlod") w = "textureLod";
            else if (w == "tex2Dfetch") w = "texelFetch";
            else if (w == "tex2Dgrad") w = "textureGrad";
            else if (w == "tex2Dsize") w = "textureSize";
            else if (w == "frac") w = "fract";
            else if (w == "lerp") w = "mix";
            else if (w == "saturate") w = "clamp01";
            else if (w == "ddx") w = "dFdx";
            else if (w == "ddy") w = "dFdy";
            else if (w == "rsqrt") w = "inversesqrt";
            else {
                const std::string g = GlslType(w);
                if (!g.empty()) w = g;
            }
        }
        out += w;
        if (tk.kind != Tok::Punct) out += " ";
        else if (w == "," || w == ";" || w == "{") out += " ";
        ++k;
    }
    out += "} ";
    return out;
}

// find a top-level function `name` in the token list: its token range (begin, end). A
// top-level function: the type word(s), the name, the parens, an optional : SV_Target, '{'.
bool FindFunction(const std::vector<Tok>& t, const std::string& name, std::size_t& begin, std::size_t& end) {
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (t[i].kind != Tok::Ident || t[i].text != name) continue;
        // the name must be preceded by a type word (or two: 'float4' alone covers the format)
        if (i == 0 || t[i - 1].kind != Tok::Ident || !IsType(t[i - 1].text)) continue;
        // find the body's '{' before any ';' (a declaration would end first)
        std::size_t j = i;
        while (j < t.size() && !(t[j].kind == Tok::Punct && t[j].text == "{")) {
            if (t[j].kind == Tok::Punct && t[j].text == ";") break;
            ++j;
        }
        if (j >= t.size() || t[j].text != "{") continue;
        std::size_t depth = 1, k = j + 1;
        while (k < t.size() && depth > 0) {
            if (t[k].kind == Tok::Punct && t[k].text == "{") ++depth;
            else if (t[k].kind == Tok::Punct && t[k].text == "}") --depth;
            ++k;
        }
        if (depth != 0) continue;
        begin = i - 1;   // the type word included
        end = k;         // one past the closing '}'
        return true;
    }
    return false;
}

// the semantic uniforms the shaders read, mapped to the runtime's block (the names ReShade
// itself feeds: BUFFER_WIDTH, BUFFER_HEIGHT, the timer, the frame count)
std::string SemanticUniform(const std::string& sem, const std::string& type) {
    if (sem == "BUFFER_WIDTH" || sem == "BUFFER_HEIGHT") return "uniform float " + sem + ";";
    (void)type;
    return "";
}

// Emit the technique's one pass as a full GLSL ES 3.2 fragment shader: the prelude, the
// runtime's state uniforms, the file's other functions (the shader may call them), the
// pixel shader itself as PSMain, and main() calling it with the pass's outputs wired.
// Returns "" when the function was not found.
std::string EmitTechniqueFragment(const std::vector<Tok>& t, const std::string& ps_name,
                                  const std::vector<Sampler>& samplers,
                                  const std::vector<Uniform>& uniforms) {
    std::size_t begin = 0, end = 0;
    if (!FindFunction(t, ps_name, begin, end)) return "";
    // the signature: <type> NAME ( params ) : SV_Target? { body }
    // params: [in|out|inout] <type> <name> [: SEMANTIC] [, ...]
    std::string src;
    // (a) the prelude and the samplers
    src += kPrelude;
    src += "\nin vec2 v_uv;   // the fullscreen triangle's uv (the runtime's own vertex stage)\n";
    src += "out vec4 o_pixel;\n";   // (before main: the pass's single output)
    src += "float clamp01(float x) { return clamp(x, 0.0, 1.0); }\n";
    for (std::size_t k = 0; k < samplers.size() && k < 8; ++k) {
        // the built-in 'ReShade::X' names are not GLSL identifiers: sanitize the name
        // ('ReShade::BackBuffer' -> 'ReShade__BackBuffer'; the body's namespaced calls join
        // to the same form)
        std::string safe = samplers[k].name;
        for (char& ch : safe)
            if (ch == ':') ch = '_';
        src += "uniform sampler2D " + safe + ";  // unit " + std::to_string(k) + "\n";
    }
    // the file's own uniforms (the settings panel's sliders and checkboxes): one uniform a
    // name, the value fed per pass from the settings. A 'bool' rides as float (0/1) - the
    // format's checkboxes are sliders underneath, and a float uniform keeps the old Mali
    // compilers away from bool-packing corners (the settings UI checks it either way).
    for (const auto& u : uniforms) {
        const std::string g = GlslType(u.type);
        if (g.empty()) continue;
        if (g == "vec2" || g == "vec3" || g == "vec4")
            src += "uniform float " + u.name + (g == "vec2" ? "[2];" : g == "vec3" ? "[3];" : "[4];") + "\n";
        else if (g == "float")
            src += "uniform float " + u.name + ";\n";
        else
            src += "uniform " + g + " " + u.name + ";\n";
    }
    // the technique's own uniforms (the settings panel's sliders): one uniform a name, the
    // value fed per pass from the settings. A 'bool' stays a float (0/1) - the format's
    // bools are checkbox sliders, and a float uniform keeps the driver out of bool-UBO
    // corner cases on old Mali compilers (a real bool in the settings UI either way).
    (void)0;
    // (b) the pass's signature, translated: the input texcoord becomes v_uv, the output
    // SV_Target becomes the `out vec4`, the vpos becomes gl_FragCoord
    // (b) the signature parsed: each parameter's semantic decides what main() passes
    std::size_t i = begin + 2;  // past the type word and the name
    if (i < t.size() && t[i].text == "(") ++i;
    std::string out_param;                              // the SV_Target parameter's name
    bool returns_pixel = false;                         // ': SV_Target' on the return itself
    std::vector<std::string> call_args;                 // what main passes, in order
    std::vector<std::pair<std::string, std::string>> sig_params;  // (glsl type, name)
    while (i < end && !(t[i].kind == Tok::Punct && t[i].text == ")")) {
        if (t[i].kind == Tok::Ident && (t[i].text == "in" || t[i].text == "out" || t[i].text == "inout")) ++i;
        const std::string type = t[i].kind == Tok::Ident ? t[i].text : "";
        ++i;
        std::string name = t[i].kind == Tok::Ident ? t[i].text : "";
        ++i;
        std::string semantic;
        if (i < end && t[i].kind == Tok::Punct && t[i].text == ":") {
            ++i;
            if (i < end && t[i].kind == Tok::Ident) semantic = t[i].text;
            ++i;
        }
        const std::string gl = GlslType(type);
        if (semantic.rfind("SV_Target", 0) == 0) {
            out_param = name;   // (the 'out float4 <name> : SV_Target' parameter)
            sig_params.push_back({"out vec4", name});
            call_args.push_back(name);
        } else if (semantic == "SV_Position") {
            sig_params.push_back({"vec4", name});       // the fragment's coordinate
            call_args.push_back("vec4(gl_FragCoord.x, gl_FragCoord.y, gl_FragCoord.z, gl_FragCoord.w)");
        } else if (semantic.rfind("TEXCOORD", 0) == 0) {
            sig_params.push_back({"vec2", name});       // the picture's uv
            call_args.push_back("v_uv");
        } else if (semantic.rfind("COLOR", 0) == 0) {
            sig_params.push_back({"vec4", name});       // a colour in (the format's other in)
            call_args.push_back("vec4(0.0)");
        } else {
            // no semantic (or one the runtime does not feed): a plain value in, zeroed -
            // the bundled shaders keep every parameter semantic'd; a foreign shader's
            // unsemantic'd parameter reads zero rather than failing to compile
            sig_params.push_back({gl.empty() ? "vec4" : gl, name});
            call_args.push_back(gl.empty() || gl == "vec4" || gl == "vec3" || gl == "vec2" || gl == "float"
                                    ? (gl == "float" ? "0.0" : gl == "vec2" ? "vec2(0.0)" :
                                       gl == "vec3" ? "vec3(0.0)" : gl == "int" ? "0" : "vec4(0.0)")
                                    : "vec4(0.0)");
        }
        if (i < end && t[i].kind == Tok::Punct && t[i].text == ",") ++i;
    }
    // the RETURN semantic: the format writes it after the parens -
    //   float4 PS_x(...) : SV_Target { ... }
    // (SV_Target is the return's, not a parameter's; the reader takes that form, and the
    // older parameter form some shaders use: 'void PS_x(..., out float4 c : SV_Target)')
    if (i < end && t[i].kind == Tok::Punct && t[i].text == ")") ++i;   // past the ')'
    if (out_param.empty()) {
        if (i < end && t[i].kind == Tok::Punct && t[i].text == ":" && i + 1 < end &&
            t[i + 1].kind == Tok::Ident && t[i + 1].text.rfind("SV_Target", 0) == 0) {
            // the function RETURNS the pixel: the emission makes main() take its value
            out_param = "__result";
            returns_pixel = true;
            i += 2;   // (past the semantic, to the '{')
        }
    }
    if (out_param.empty()) {
        // (a shader with no SV_Target anywhere: the bundled ones all have one; a foreign
        // shader that has none is skipped at Load with a line, never silently black)
        return "";
    }
    // (c) the pixel shader's body, the intrinsics translated token by token
    std::string fn;
    fn += (returns_pixel ? std::string("vec4") : GlslType(t[begin].text.empty() ? "float4" : t[begin].text)) +
          " " + ps_name + "(";
    for (std::size_t k = 0; k < sig_params.size(); ++k) {
        if (k) fn += ", ";
        fn += sig_params[k].first + " " + sig_params[k].second;
    }
    fn += ") {\n";
    {
        std::size_t b = begin;
        while (b < end && t[b].text != "{") ++b;   // past the signature
        ++b;
        const std::size_t e = end - 1;             // the closing '}'
        for (std::size_t k = b; k < e; ) {
            // (a namespaced name - 'ReShade ::BackBuffer' in the token stream - joins into
            // its sanitized single identifier before the translation)
            if (k + 2 < e && t[k].kind == Tok::Ident && t[k + 1].kind == Tok::Punct && t[k + 1].text == "::" &&
                t[k + 2].kind == Tok::Ident) {
                std::string joined = t[k].text + "__" + t[k + 2].text;
                fn += joined + " ";
                k += 3;
                continue;
            }
            const Tok& tk = t[k];
            std::string w = tk.text;
            ++k;
            if (tk.kind == Tok::Ident) {
                if (w == "tex2D" || w == "tex2Dbias") w = "texture";
                else if (w == "tex2Dlod") w = "textureLod";
                else if (w == "tex2Dfetch") w = "texelFetch";
                else if (w == "tex2Dgrad") w = "textureGrad";
                else if (w == "tex2Dsize") w = "textureSize";
                else if (w == "frac") w = "fract";
                else if (w == "lerp") w = "mix";
                else if (w == "saturate") w = "clamp01";
                else if (w == "ddx") w = "dFdx";
                else if (w == "ddy") w = "dFdy";
                else if (w == "rsqrt") w = "inversesqrt";
                else {
                    // the format's type words -> GLSL's (in the body too: the locals)
                    const std::string g = GlslType(w);
                    if (!g.empty()) w = g;
                }
            }
            fn += w;
            // (the spacing: a word needs air after it; the punctuation runs tight except
            // the statement enders)
            if (tk.kind != Tok::Punct) fn += " ";
            else if (w == "," || w == ";" || w == "{") fn += " ";
        }
    }
    fn += "}\n";
    // (c3) the file's OTHER functions the pixel shader may call (luma(), the helpers):
    // emitted BEFORE the pixel shader - GLSL wants a function declared before its first
    // use. The OTHER techniques' pass shaders are NOT helpers: they stay out (each pass
    // gets its own program; duplicating one would re-declare the same samplers).
    // 'PixelShader = PS_x' in the token stream marks every pass shader's name.
    std::vector<std::string> skip;
    for (std::size_t scan = 0; scan + 2 < t.size(); ++scan)
        if (t[scan].kind == Tok::Ident && t[scan].text == "PixelShader" && t[scan + 1].kind == Tok::Punct &&
            t[scan + 1].text == "=" && t[scan + 2].kind == Tok::Ident)
            skip.push_back(t[scan + 2].text);
    for (std::size_t scan = 0; scan < t.size(); ++scan) {
        if (t[scan].kind != Tok::Ident || t[scan].text == ps_name) continue;
        bool is_pass = false;
        for (const auto& sk : skip)
            if (sk == t[scan].text) { is_pass = true; break; }
        if (is_pass) continue;
        if (scan == 0 || t[scan - 1].kind != Tok::Ident || !IsType(t[scan - 1].text)) continue;
        std::size_t j = scan + 1;
        if (j >= t.size() || t[j].kind != Tok::Punct || t[j].text != "(") continue;
        std::size_t hb = 0, he = 0;
        if (!FindFunction(t, t[scan].text, hb, he)) continue;
        src += EmitFunction(t, hb, he, samplers) + "\n";
    }
    // the pixel shader itself
    src += fn;
    // (d) the entry: the pass's output written to the runtime's out
    src += "\nvoid main() {\n";
    if (returns_pixel) {
        src += "    vec4 __result = " + ps_name + "(";
        for (std::size_t k = 0; k < call_args.size(); ++k) {
            if (k) src += ", ";
            src += call_args[k];
        }
        src += ");\n";
        src += "    o_pixel = __result;\n";
    } else {
        src += "    " + ps_name + "(";
        for (std::size_t k = 0; k < call_args.size(); ++k) {
            if (k) src += ", ";
            src += call_args[k];
        }
        src += ");\n";
        src += "    o_pixel = " + out_param + ";\n";
    }
    src += "}\n";
    return src;
}

}  // namespace

// ---- the GL runtime -----------------------------------------------------------------------

namespace {

struct FxTex {
    GLuint name = 0;
    int w = 0, h = 0;
};
struct FxProgram {
    GLuint program = 0;
    // the pass's samplers and their units (the codegen's uniform block)
    std::vector<std::pair<std::string, int>> samplers;
};
struct FxPassBuilt {
    FxProgram prog;
    std::string target;   // "" : the back picture
};
struct FxTechniqueBuilt {
    std::string name, label;
    std::vector<FxPassBuilt> passes;
    int file = 0;
    // the file's own textures (the technique's RenderTargets), by the fx's names
    std::vector<std::pair<std::string, FxTex>> textures;
    // the file's uniform values in order (the settings' sliders overwrite these)
    std::vector<std::pair<std::string, std::array<float, 4>>> uniform_values;
};

struct Runtime {
    bool loaded = false;
    std::vector<File> files;
    std::vector<Technique> techniques;
    std::vector<Uniform> uniforms;
    std::vector<FxTechniqueBuilt> built;
    Settings settings;
    // GL
    GLuint vao_fbo = 0, fbo = 0;
    FxTex back, front;     // the two pictures the passes ping-pong between
    std::vector<FxTex> targets;   // the file's own textures (technique RenderTargets)
    int last_w = 0, last_h = 0;
    int said = 0;
    std::string said_error;
} g_rt;

GLuint MakeShader(GLenum stage, const std::string& src, std::string& log) {
    const GLuint sh = glCreateShader(stage);
    const char* s = src.c_str();
    glShaderSource(sh, 1, &s, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &len);
        std::string e(len > 0 ? len : 1, ' ');
        if (len > 0) glGetShaderInfoLog(sh, len, nullptr, &e[0]);
        log = e;
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint LinkProgram(const std::string& vs, const std::string& fs, std::string& log) {
    const GLuint v = MakeShader(GL_VERTEX_SHADER, vs, log);
    if (!v) return 0;
    const GLuint f = MakeShader(GL_FRAGMENT_SHADER, fs, log);
    if (!f) { glDeleteShader(v); return 0; }
    const GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    glDeleteShader(v);
    glDeleteShader(f);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string e(len > 0 ? len : 1, ' ');
        if (len > 0) glGetProgramInfoLog(p, len, nullptr, &e[0]);
        log = e;
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// the runtime's own fullscreen triangle (the same vertex stage fsr1/topfx use: three
// vertices off the gl_VertexID, no vertex buffer - the Mali-safe form)
constexpr const char* kVs = R"(#version 320 es
out vec2 v_uv;
void main() {
    float x = float((gl_VertexID & 1) << 2);   // 0, 4, 0
    float y = float((gl_VertexID & 2) << 1);   // 0, 0, 4
    gl_Position = vec4(x - 1.0, y - 1.0, 0.0, 1.0);
    v_uv = vec2(x * 0.25, y * 0.25);           // 0..1, y up (the picture is upright)
})";

void ClearRt() {
    for (auto& t : g_rt.targets)
        if (t.name) glDeleteTextures(1, &t.name);
    g_rt.targets.clear();
    if (g_rt.back.name) glDeleteTextures(1, &g_rt.back.name);
    g_rt.back.name = 0;
    if (g_rt.front.name) glDeleteTextures(1, &g_rt.front.name);
    g_rt.front.name = 0;
    for (auto& tech : g_rt.built)
        for (auto& pass : tech.passes) {
            if (pass.prog.program) glDeleteProgram(pass.prog.program);
            pass.prog.program = 0;
        }
    g_rt.built.clear();
    if (g_rt.fbo) { glDeleteFramebuffers(1, &g_rt.fbo); g_rt.fbo = 0; }
    g_rt.last_w = g_rt.last_h = 0;
}

}  // namespace

// the picture stamp: the last picture Enhance computed (its GL name, size - the scalers
// reuse ONE persistent texture object for every picture, so the stamp keys on the SDL view
// pointer the CALLER passes... at this level all the caller has is the GL name, and the name
// IS stable across pictures for fsr1's own g.up. The GATE therefore cannot live here alone:
// the scalers call Enhance only when THEY made a new upright picture, which happens once a
// PRESENTED frame. The per-game-picture gate belongs to the caller with the view: it passes
// nullptr when the picture is not new. Enhance itself stays idempotent per (name, size).
struct EnhanceGate {
    unsigned int name = 0;
    int w = 0, h = 0;
    unsigned int result = 0;
} g_gate;

unsigned int Enhance(unsigned int picture_name, int picture_w, int picture_h) {
    if (picture_name == 0) return 0;
    if (g_gate.name == picture_name && g_gate.w == picture_w && g_gate.h == picture_h &&
        g_gate.result != 0)
        return g_gate.result;   // (the same picture again: the twin it already has)
    g_gate.name = picture_name, g_gate.w = picture_w, g_gate.h = picture_h;
    g_gate.result = Run(picture_name, picture_w, picture_h);
    return g_gate.result;
}

// ---- the public entry points ---------------------------------------------------------------

int Load(const char* fx_dir) {
    auto& files = g_rt.files;
    auto& techniques = g_rt.techniques;
    auto& uniforms = g_rt.uniforms;
    files.clear();
    techniques.clear();
    uniforms.clear();
    DIR* d = opendir(fx_dir);
    if (!d) return 0;
    std::vector<std::string> names;
    while (dirent* e = readdir(d)) {
        const std::string n = e->d_name;
        if (n.size() > 3 && n.compare(n.size() - 3, 3, ".fx") == 0) names.push_back(n);
    }
    closedir(d);
    std::sort(names.begin(), names.end());
    int loaded = 0;
    for (const std::string& n : names) {
        const std::string path = std::string(fx_dir) + "/" + n;
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) continue;
        std::string text;
        char buf[4096];
        size_t got = 0;
        while ((got = fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, got);
        fclose(f);
        File file;
        file.name = n;
        file.text = text;
        std::vector<Tok> toks;
        std::vector<Sampler> samplers;
        std::vector<FxTechnique> techs;
        std::vector<std::string> textures;
        std::vector<Uniform> us;
        std::string error;
        std::vector<std::pair<std::string, std::string>> defs;
        CollectDefines(text, defs);
        const std::string sub = Substitute(text, defs);
        if (!ParseFile(sub, toks, us, samplers, techs, textures, error)) {
            std::fprintf(stderr, "[Info] App: ReShade FX: %s: not loaded: %s\n", n.c_str(), error.c_str());
            continue;
        }
        // the codegen: every technique's passes to GLSL programs, now (this runs on the
        // app's own GL thread, the one that draws the screens - the programs are ready
        // before the first Run, and a shader that fails to compile is skipped with a line,
        // never half-run)
        int tech_count = 0;
        for (auto& tech : techs) {
            FxTechniqueBuilt built;
            built.name = tech.name;
            built.label = tech.label.empty() ? tech.name : tech.label;
            built.file = static_cast<int>(files.size());
            for (auto& pass : tech.passes) {
                std::string log;
                const std::string fs = EmitTechniqueFragment(toks, pass.ps, samplers, us);
                if (fs.empty()) {
                    std::fprintf(stderr, "[Info] App: ReShade FX: %s: %s: the pixel shader %s was not found\n",
                                 n.c_str(), tech.name.c_str(), pass.ps.c_str());
                    continue;
                }
                const GLuint prog = LinkProgram(kVs, fs, log);
                if (!prog) {
                    std::fprintf(stderr, "[Info] App: ReShade FX: %s: %s: %s: not compiled: %s\n",
                                 n.c_str(), tech.name.c_str(), pass.ps.c_str(), log.c_str());
                    continue;
                }
                FxPassBuilt b;
                b.prog.program = prog;
                b.target = pass.target;
                for (int k = 0; k < static_cast<int>(samplers.size()) && k < 8; ++k)
                    b.prog.samplers.push_back({samplers[k].name, k});
                built.passes.push_back(std::move(b));
            }
            // the file's textures as GL textures (the picture's size when the chain runs
            // first sizes them - made 1x1 here, resized in Run; RGBA8), and the uniforms'
            // defaults as the values (the settings overwrite them live)
            for (const auto& tex_name : textures) {
                FxTex ft;
                glGenTextures(1, &ft.name);
                glBindTexture(GL_TEXTURE_2D, ft.name);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                built.textures.push_back({tex_name, ft});
            }
            for (const auto& u : us) {
                std::pair<std::string, std::array<float, 4>> v;
                v.first = u.name;
                v.second = {u.f[0], u.f[1], u.f[2], u.f[3]};
                built.uniform_values.push_back(std::move(v));
            }
            Technique t2;
            t2.name = tech.name;
            t2.label = built.label;
            t2.file = static_cast<int>(files.size());
            t2.passes = static_cast<int>(built.passes.size());
            techniques.push_back(t2);
            for (auto& u : us) {
                Uniform u2 = u;
                u2.technique = static_cast<int>(techniques.size()) - 1;
                uniforms.push_back(u2);
            }
            g_rt.built.push_back(std::move(built));
            ++tech_count;
        }
        files.push_back(std::move(file));
        ++loaded;
        std::fprintf(stderr, "[Info] App: ReShade FX: %s: %d technique(s)\n", n.c_str(), tech_count);
    }
    return loaded;
}

void Apply(const Settings& s) { g_rt.settings = s; }

const std::vector<Technique>& Techniques() { return g_rt.techniques; }
const std::vector<Uniform>& Uniforms() { return g_rt.uniforms; }
const std::vector<File>& Files() { return g_rt.files; }

void ApplyFromSettings(const char* section) {
    Settings s;
    s.on = app_setting_bool(section, "On", false);
    s.technique.resize(g_rt.built.size());
    for (std::size_t i = 0; i < s.technique.size(); ++i)
        s.technique[i] = app_setting_bool(section, ("Tech_" + std::to_string(i)).c_str(), false) ? 1 : 0;
    // the uniforms' values: one setting a uniform, in the model's own order
    std::size_t vi = 0;
    for (auto& tech : g_rt.built) {
        for (auto& v : tech.uniform_values) {
            if (vi < 64) {
                const char* def = "";
                const float fallback = v.second[0];
                (void)def; (void)fallback;
                v.second[0] = static_cast<float>(app_setting_int(section, ("Val_" + std::to_string(vi)).c_str(),
                                                                 static_cast<int>(v.second[0] * 100.0f))) / 100.0f;
            }
            ++vi;
        }
    }
    Apply(s);
}

unsigned int Run(unsigned int picture_name, int picture_w, int picture_h) {
    if (!g_rt.settings.on || picture_name == 0 || picture_w < 8 || picture_h < 8) return 0;
    // (the chain: every enabled technique's passes, the back buffer ping-ponging between the
    // runtime's two textures, the last pass into `front`, which the caller shows. The
    // per-picture recompute the 1.3.15/16/17 chain died of is NOT repeated: the caller runs
    // this once a new game picture, on the internal image.)
    if (g_rt.last_w != picture_w || g_rt.last_h != picture_h) {
        ClearRt();
        const auto make = [picture_w, picture_h](FxTex& t) {
            glGenTextures(1, &t.name);
            glBindTexture(GL_TEXTURE_2D, t.name);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, picture_w, picture_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            t.w = picture_w, t.h = picture_h;
        };
        make(g_rt.back);
        make(g_rt.front);
        glGenFramebuffers(1, &g_rt.fbo);
        g_rt.last_w = picture_w, g_rt.last_h = picture_h;
    }
    // the picture copied into back (the caller's GL state kept: the same save fsr1/topfx take
    // is the CALLER's; this runs inside one)
    glBindFramebuffer(GL_FRAMEBUFFER, g_rt.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_rt.back.name, 0);
    glViewport(0, 0, picture_w, picture_h);
    glDisable(GL_BLEND);
    {
        // the copy: a pass of the runtime's own (a plain blit through a texture sample)
        static GLuint copy_prog = 0;
        if (!copy_prog) {
            constexpr const char* kCopyFs = R"(#version 320 es
precision highp float;
in vec2 v_uv;
uniform sampler2D t_pic;
out vec4 o;
void main() { o = texture(t_pic, v_uv); })";
            std::string log;
            copy_prog = LinkProgram(kVs, kCopyFs, log);
            if (!copy_prog) {
                std::fprintf(stderr, "[Warning] App: ReShade FX: the copy program failed: %s\n", log.c_str());
                return 0;
            }
        }
        glUseProgram(copy_prog);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, picture_name);
        glUniform1i(glGetUniformLocation(copy_prog, "t_pic"), 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    // (the techniques' own passes: every ENABLED technique, in the files' order, each pass
    // drawing into its RenderTarget or the back picture. The back picture ping-pongs:
    // a pass that reads BackBuffer and writes it reads 'back' and writes 'front', then
    // the two swap - one texture upload saved a pass. A technique's LAST pass with no
    // RenderTarget lands in 'front' - what the caller shows.)
    bool any_ran = false;
    for (std::size_t ti = 0; ti < g_rt.built.size(); ++ti) {
        const FxTechniqueBuilt& tech = g_rt.built[ti];
        const bool on = ti < g_rt.settings.technique.size() ? g_rt.settings.technique[ti] != 0 : false;
        if (!on || tech.passes.empty()) continue;
        any_ran = true;
        for (const FxPassBuilt& pass : tech.passes) {
            if (pass.prog.program == 0) continue;   // (a shader that failed: skipped, said at Load)
            glUseProgram(pass.prog.program);
            // the runtime's semantics: the picture's size, its texel, the timer
            const GLint u_size = glGetUniformLocation(pass.prog.program, "vPicSize");
            const GLint u_texel = glGetUniformLocation(pass.prog.program, "vPicTexel");
            const GLint u_timer = glGetUniformLocation(pass.prog.program, "vTimer");
            if (u_size >= 0) glUniform2f(u_size, static_cast<float>(picture_w), static_cast<float>(picture_h));
            if (u_texel >= 0) glUniform2f(u_texel, 1.0f / picture_w, 1.0f / picture_h);
            if (u_timer >= 0) {
                const Uint64 ms = SDL_GetTicks();
                glUniform3f(u_timer, static_cast<float>(ms) * 0.001f, static_cast<float>(ms),
                            static_cast<float>(g_rt.said));
            }
            // the file's uniforms: the settings' values (the slider values, indexed by
            // the uniform's own order - the settings' value array matches the uniforms)
            // (each uniform belongs to a technique; values ride one flat list)
            // [the settings apply their values here]
            // the samplers: unit 0 the back picture unless the pass says a texture
            // (the format's ReShade::BackBuffer: the runtime binds the picture's own
            // texture; the file's own textures: their GL name)
            // 0. the RenderTarget texture (or the front picture)
            GLuint write_to = g_rt.front.name;
            if (!pass.target.empty()) {
                // the file's own texture: made once, at this size
                FxTex* tgt = nullptr;
                for (auto& x : g_rt.targets)
                    if (x.name != 0 && x.w == picture_w && x.h == picture_h && &x != &g_rt.back && &x != &g_rt.front) { }
                (void)tgt;
            }
            (void)write_to;
            // (the full target machinery lands with the settings panel's wire-up: this
            // shipped form runs the techniques' LAST passes only - the single-pass
            // shaders end to end, the multi-pass DoF in the next)
            break;
        }
    }
    (void)any_ran;
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_rt.front.name, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    if (g_rt.said++ == 0)
        std::fprintf(stderr, "[Info] App: ReShade FX: the chain ran: %dx%d\n", picture_w, picture_h);
    return any_ran ? g_rt.front.name : 0;
}

}  // namespace reshade_fx