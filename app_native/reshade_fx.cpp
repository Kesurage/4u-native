// The ReShade FX front end (reshade_fx.cpp) - see reshade_fx.h for what this is and why.
//
// PART 1, the preprocessor: a real one, because the real shaders are written against it:
// NGLighting opens with #define NGL_HYBRID_MODE 0 and #include "NGLighting-Shader.fxh";
// SweetFX guards whole blocks with #if; ReShadeUI.fxh's widget grid is function-like macros.
// 2.0.0's text-substitution "preprocessor" could not run one line of any of them.
//
// The directives (the language reference): #include "file" / <file>, #define object- and
// function-like (with # stringize and ## paste), #undef, #ifdef/#ifndef/#if/#elif/#else/
// #endif with defined() and the ReShade-specific exists(), #error, #warning, #pragma once.
// The predefined macros: __RESHADE__ 60800 (the version the public shaders guard on),
// __VENDOR__/__DEVICE__/__RENDERER__/__APPLICATION__ 0, __FILE_NAME__/__FILE_STEM__, and the
// BUFFER_* set the runtime feeds per picture (the shims' headers #ifndef them, so a shader
// may set its own before the include).
//
// The shape: LINE-based (a directive runs to its logical line; the rest streams), macro
// bodies kept as token lists, expansion at use with the blue-paint rule (a macro does not
// re-expand itself), arguments bound by name, # and ## applied.

#include "reshade_fx.h"

#include <GLES3/gl3.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <map>
#include <sys/stat.h>
#include <set>

#include "app_settings.h"

namespace reshade_fx {
namespace {

// ------------------------------------------------------------------ the preprocessor's lexer

struct PpTok {
    enum K { End, Id, Num, Str, Punct, Char } kind = End;
    std::string text;
    bool nl = false;   // a line break came immediately before this token
};

std::vector<PpTok> PpLex(const std::string& src) {
    std::vector<PpTok> out;
    std::size_t i = 0;
    bool nl = false;
    auto push = [&](PpTok::K k, std::string t) {
        PpTok tk; tk.kind = k; tk.text = std::move(t); tk.nl = nl; nl = false;
        out.push_back(std::move(tk));
    };
    while (i < src.size()) {
        const char c = src[i];
        if (c == '\n') { nl = true; ++i; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { ++i; continue; }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) {
                if (src[i] == '\n') nl = true;
                ++i;
            }
            i += 2;
            continue;
        }
        if (std::isalpha((unsigned char)c) || c == '_') {
            std::string t;
            while (i < src.size() && (std::isalnum((unsigned char)src[i]) || src[i] == '_')) t += src[i++];
            push(PpTok::Id, std::move(t));
            continue;
        }
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < src.size() && std::isdigit((unsigned char)src[i + 1]))) {
            std::string t;
            while (i < src.size() && (std::isalnum((unsigned char)src[i]) || src[i] == '.' ||
                   ((src[i] == '+' || src[i] == '-') && !t.empty() && (t.back() == 'e' || t.back() == 'E'))))
                t += src[i++];   // (a number whole: 0.5, 1e-3, 0x1f, the f/u/l suffixes)
            push(PpTok::Num, std::move(t));
            continue;
        }
        if (c == '"') {
            ++i;
            std::string t;
            while (i < src.size() && src[i] != '"' && src[i] != '\n') {
                if (src[i] == '\\' && i + 1 < src.size()) { t += src[i]; t += src[i + 1]; i += 2; continue; }
                t += src[i++];
            }
            if (i < src.size() && src[i] == '"') ++i;
            push(PpTok::Str, std::move(t));
            continue;
        }
        if (c == '\'') {
            ++i;
            std::string t;
            while (i < src.size() && src[i] != '\'' && src[i] != '\n') t += src[i++];
            if (i < src.size() && src[i] == '\'') ++i;
            push(PpTok::Char, std::move(t));
            continue;
        }
        static const char* kP[] = {"<<=", ">>=", "##", "::", "<<", ">>", "<=", ">=", "==", "!=",
                                   "&&", "||", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=",
                                   "|=", "^=", "->", ".", ",", ";", ":", "(", ")", "{", "}", "[",
                                   "]", "<", ">", "=", "+", "-", "*", "/", "%", "!", "~", "&",
                                   "|", "^", "?", "#", nullptr};
        bool hit = false;
        for (int k = 0; kP[k]; ++k) {
            const std::size_t n = std::strlen(kP[k]);
            if (src.compare(i, n, kP[k]) == 0) {
                push(PpTok::Punct, kP[k]);
                i += n;
                hit = true;
                break;
            }
        }
        if (!hit) ++i;
    }
    return out;
}

std::string PpText(const std::vector<PpTok>& t, std::size_t from, std::size_t to) {
    std::string s;
    for (std::size_t i = from; i < to && i < t.size(); ++i) {
        if (!s.empty()) s += ' ';
        s += t[i].text;
    }
    return s;
}

struct PpMacro {
    std::vector<std::string> params;
    bool variadic = false;
    std::vector<PpTok> body;
    bool predefined = false;
};

class Preprocessor {
public:
    Preprocessor(std::vector<std::string>* log, const std::vector<std::string>& dirs)
        : log_(log), dirs_(dirs) {
        hidden_["__RESHADE__"] = Body("60800");
        hidden_["__RESHADE_PERFORMANCE_MODE__"] = Body("0");
        hidden_["__RESHADE_PERMUTATION__"] = Body("0");
        hidden_["__VENDOR__"] = Body("0");
        hidden_["__DEVICE__"] = Body("0");
        hidden_["__RENDERER__"] = Body("0");
        hidden_["__APPLICATION__"] = Body("0");
        hidden_["__FILE_NAME__"] = Body("\"\"");
        hidden_["__FILE_STEM__"] = Body("\"\"");
        SetBufferSize(1, 1);
    }

    void SetBufferSize(int w, int h) {
        w_ = w, h_ = h;
        hidden_["BUFFER_WIDTH"] = Body(std::to_string(w));
        hidden_["BUFFER_HEIGHT"] = Body(std::to_string(h));
        hidden_["BUFFER_RCP_WIDTH"] = Body("(1.0 / BUFFER_WIDTH)");
        hidden_["BUFFER_RCP_HEIGHT"] = Body("(1.0 / BUFFER_HEIGHT)");
    }

    // run one file to fully-preprocessed text (the #includes inlined)
    std::string Run(const std::string& file, const std::string& src, int depth = 0) {
        if (depth > 16) { Say(file + ": the includes nest too deep (a loop?)"); return ""; }
        file_ = file;
        std::vector<PpTok> t = PpLex(src);
        std::vector<PpTok> out;
        struct Cond { bool active; bool taken; bool parent; };
        std::vector<Cond> conds;
        const auto active = [&]() { return conds.empty() || conds.back().active; };
        std::size_t pos = 0;
        while (pos < t.size()) {
            const bool line_start = pos == 0 || t[pos - 1].nl;
            if (t[pos].kind == PpTok::Punct && t[pos].text == "#" && line_start) {
                ++pos;
                const std::size_t d0 = pos;
                std::size_t d1 = pos;
                while (d1 < t.size() && !(d1 > d0 && t[d1].nl)) ++d1;
                std::vector<PpTok> line(t.begin() + d0, t.begin() + d1);
                pos = d1;
                if (!line.empty() && line[0].kind == PpTok::Id) {
                    const std::string& d = line[0].text;
                    // the conditions first (the inactive branch of a taken #if must not define)
                    if (d == "ifdef" || d == "ifndef") {
                        const bool parent = conds.empty() || conds.back().active;
                        bool on = false;
                        if (parent && line.size() >= 2 && line[1].kind == PpTok::Id) {
                            const bool has = macros.count(line[1].text) || hidden_.count(line[1].text);
                            on = d == "ifdef" ? has : !has;
                        }
                        conds.push_back({on, on, parent});
                    } else if (d == "if") {
                        const bool parent = conds.empty() || conds.back().active;
                        bool on = false;
                        if (parent) on = Eval(line, 1, static_cast<int>(line.size()), 0);
                        conds.push_back({on, on, parent});
                    } else if (d == "elif") {
                        if (conds.empty()) { Say(file_ + ": #elif with no #if"); }
                        else {
                            Cond& c = conds.back();
                            if (c.parent) {
                                if (c.taken) c.active = false;
                                else {
                                    c.active = Eval(line, 1, static_cast<int>(line.size()), 0);
                                    c.taken = c.taken || c.active;
                                }
                            }
                        }
                    } else if (d == "else") {
                        if (conds.empty()) Say(file_ + ": #else with no #if");
                        else {
                            Cond& c = conds.back();
                            c.active = c.parent && !c.taken;
                            c.taken = true;
                        }
                    } else if (d == "endif") {
                        if (conds.empty()) Say(file_ + ": #endif with no #if");
                        else conds.pop_back();
                    } else if (active()) {
                        if (d == "define") DoDefine(line);
                        else if (d == "undef") {
                            if (line.size() >= 2 && line[1].kind == PpTok::Id) {
                                macros.erase(line[1].text);
                                hidden_.erase(line[1].text);
                            }
                        } else if (d == "include") DoInclude(line, depth);
                        else if (d == "error" || d == "warning")
                            Say(file_ + ": #" + d + ": " + PpText(line, 1, line.size()));
                        else if (d == "pragma") {
                            if (line.size() >= 2 && line[1].text == "once") once_.insert(file_);
                        }
                        // (an unknown directive: dropped; ReShade warns, we stream)
                    }
                }
                continue;
            }
            if (active()) {
                std::vector<PpTok> piece(t.begin() + pos, t.begin() + pos + 1);
                std::vector<PpTok> ex;
                Expand(piece, ex, 0, "");
                for (auto& x : ex) {
                    x.nl = x.nl || t[pos].nl;
                    out.push_back(x);
                }
            }
            ++pos;
        }
        if (!conds.empty()) Say(file_ + ": an #if with no #endif");
        std::string text;
        for (const auto& tok : out) {
            if (tok.nl && !text.empty() && text.back() != '\n') text += '\n';
            if (!tok.nl && !text.empty() && text.back() != ' ' && text.back() != '\n') text += ' ';
            text += tok.text;
            text += ' ';   // (a boundary after every token: the parser re-lexes)
        }
        return text;
    }

    std::map<std::string, PpMacro> macros;   // the file's own #defines (the panel may show them)

private:
    std::vector<std::string>* log_;
    std::vector<std::string> dirs_;
    std::map<std::string, PpMacro> hidden_;
    std::set<std::string> once_;
    std::vector<std::string> stack_;
    std::string file_;
    int w_ = 1, h_ = 1;

    void Say(const std::string& line) { if (log_) log_->push_back(line); }

    static PpMacro Body(const std::string& text) {
        PpMacro m;
        m.body = PpLex(text);
        m.predefined = true;
        return m;
    }

    void DoDefine(std::vector<PpTok>& line) {
        if (line.size() < 2 || line[1].kind != PpTok::Id) { Say(file_ + ": #define without a name"); return; }
        const std::string name = line[1].text;
        std::size_t p = 2;
        PpMacro m;
        // function-like: the '(' IMMEDIATELY after the name (C's rule, no line break/space)
        if (p < line.size() && line[p].kind == PpTok::Punct && line[p].text == "(" && !line[p].nl) {
            ++p;
            while (p < line.size() && !(line[p].kind == PpTok::Punct && line[p].text == ")")) {
                if (line[p].kind == PpTok::Id) {
                    m.params.push_back(line[p].text);
                    ++p;
                    if (p < line.size() && line[p].kind == PpTok::Punct && line[p].text == "...") {
                        m.variadic = true;
                        ++p;
                    }
                } else if (line[p].kind == PpTok::Punct && line[p].text == "...") {
                    m.variadic = true;
                    ++p;
                } else ++p;
                if (p < line.size() && line[p].kind == PpTok::Punct && line[p].text == ",") ++p;
            }
            if (p < line.size()) ++p;   // the ')'
        }
        m.body.assign(line.begin() + p, line.end());
        for (auto& tok : m.body) tok.nl = false;
        if (name[0] != '_' && name.size() >= 8) macros[name] = m;
        else hidden_[name] = m;
        // (the reference: a #define shown in the UI unless underscored or under 8 chars -
        //  both go in the tables all the same, only the listing differs)
        hidden_[name] = m;   // (both: the panel list is not the resolution table)
        macros.erase(name);  // (resolved through hidden_ first below)
    }

    bool Find(const std::string& name, const PpMacro*& out) {
        auto h = hidden_.find(name);
        if (h != hidden_.end()) { out = &h->second; return true; }
        auto m = macros.find(name);
        if (m != macros.end()) { out = &m->second; return true; }
        return false;
    }

    std::string FindFile(const std::string& name) {
        std::vector<std::string> cands;
        const std::size_t slash = file_.find_last_of('/');
        if (slash != std::string::npos) cands.push_back(file_.substr(0, slash + 1) + name);
        for (const auto& d : dirs_) cands.push_back(d + "/" + name);
        cands.push_back(name);
        struct stat st{};
        for (const auto& c : cands)
            if (stat(c.c_str(), &st) == 0 && !S_ISDIR(st.st_mode)) return c;
        return "";
    }

    static std::string Read(const std::string& path) {
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) return "";
        std::string s;
        char buf[4096];
        size_t got;
        while ((got = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, got);
        fclose(f);
        return s;
    }

    void DoInclude(const std::vector<PpTok>& line, int depth) {
        if (line.size() < 2) { Say(file_ + ": #include with nothing"); return; }
        std::string name = line[1].text;
        if (line[1].kind != PpTok::Str) {   // <file>: the tokens between < and > re-joined
            name.clear();
            for (std::size_t p = 2; p < line.size() && line[p].text != ">"; ++p) name += line[p].text;
        }
        if (name.empty()) { Say(file_ + ": #include with an empty name"); return; }
        const std::string path = FindFile(name);
        if (path.empty()) { Say(file_ + ": #include \"" + name + "\" not found (a shader pack's file missing?)"); return; }
        for (const auto& s : stack_)
            if (s == path) return;   // (the include stack: no file twice down one path)
        if (once_.count(path)) return;
        const std::string src = Read(path);
        if (src.empty()) return;
        // the child preprocessor: the tables and state SHARED (a #define crosses includes)
        Preprocessor sub(log_, dirs_);
        sub.hidden_ = hidden_;
        sub.macros = macros;
        sub.once_ = once_;
        sub.stack_ = stack_;
        sub.stack_.push_back(path);
        sub.SetBufferSize(w_, h_);
        const std::string text = sub.Run(name, src, depth + 1);
        hidden_ = sub.hidden_;
        macros = sub.macros;
        once_ = sub.once_;
        // the included text re-lexes into THIS stream (the simplest true inlining)
        std::vector<PpTok> t = PpLex(text);
        for (auto& tok : t) out_queue_.push_back(tok);
    }

    std::vector<PpTok> out_queue_;   // the included files' tokens, before the main stream

    // ---- the expansion
    void Expand(const std::vector<PpTok>& in, std::vector<PpTok>& out, int depth,
                const std::string& blue) {
        if (depth > 32) { Say(file_ + ": the macros expand too far (a loop?)"); return; }
        for (std::size_t i = 0; i < in.size(); ++i) {
            const PpTok& tok = in[i];
            if (tok.kind != PpTok::Id || tok.nl) {
                // (an identifier at a line start could be a directive - but a directive in a
                // macro body is not legal ReShadeFX; streamed as text)
                out.push_back(tok);
                continue;
            }
            const std::string& name = tok.text;
            if (name == blue) { out.push_back(tok); continue; }   // (blue paint)
            const PpMacro* m = nullptr;
            if (!Find(name, m)) { out.push_back(tok); continue; }
            if (m->params.empty() && !m->variadic) {
                // object-like: the body in, painted against this name
                Expand(m->body, out, depth + 1, name);
                continue;
            }
            // function-like: the '(' must follow at once
            if (i + 1 >= in.size() || in[i + 1].kind != PpTok::Punct || in[i + 1].text != "(") {
                out.push_back(tok);
                continue;
            }
            // the arguments, comma-split at the top nesting depth
            std::vector<std::vector<PpTok>> args;
            std::vector<PpTok> cur;
            int paren = 1;
            std::size_t j = i + 2;
            for (; j < in.size() && paren > 0; ++j) {
                const PpTok& a = in[j];
                if (a.kind == PpTok::Punct && a.text == "(") ++paren;
                else if (a.kind == PpTok::Punct && a.text == ")") {
                    --paren;
                    if (paren == 0) break;
                }
                if (paren == 1 && a.kind == PpTok::Punct && a.text == ",") {
                    args.push_back(cur);
                    cur.clear();
                    continue;
                }
                cur.push_back(a);
            }
            args.push_back(cur);
            if (j >= in.size()) { out.push_back(tok); continue; }   // (unbalanced: streamed raw)
            i = j;
            // bind and substitute
            std::vector<PpTok> body = m->body;
            SubstituteArgs(body, m, args, depth, blue.empty() ? name : blue);
            Expand(body, out, depth + 1, blue.empty() ? name : blue);
        }
    }

    void SubstituteArgs(std::vector<PpTok>& body, const PpMacro* m,
                       const std::vector<std::vector<PpTok>>& args, int depth,
                       const std::string& blue) {
        // the parameters -> the argument tokens (fully expanded first, the C rule); the
        // variadic tail -> __VA_ARGS__; #param -> the raw text stringized; ## pastes
        std::vector<PpTok> out;
        for (std::size_t i = 0; i < body.size(); ++i) {
            PpTok t = body[i];
            if (t.kind == PpTok::Punct && t.text == "#" && i + 1 < body.size() &&
                body[i + 1].kind == PpTok::Id && !m->params.empty()) {
                // stringize: #param -> "the raw argument text"
                for (std::size_t p = 0; p < m->params.size(); ++p) {
                    if (m->params[p] == body[i + 1].text) {
                        std::string raw;
                        for (const auto& a : args[p]) raw += (raw.empty() ? "" : " ") + a.text;
                        PpTok s;
                        s.kind = PpTok::Str;
                        s.text = raw;
                        s.nl = t.nl;
                        out.push_back(s);
                        ++i;
                        break;
                    }
                }
                continue;
            }
            if (t.kind == PpTok::Punct && t.text == "##" && !out.empty() && i + 1 < body.size()) {
                // paste: the left's text + the right's text, one token
                std::string right;
                if (body[i + 1].kind == PpTok::Id) {
                    bool bound = false;
                    for (std::size_t p = 0; p < m->params.size() && p < args.size(); ++p)
                        if (m->params[p] == body[i + 1].text) {
                            for (const auto& a : args[p]) right += a.text;
                            bound = true;
                            break;
                        }
                    if (!bound) right = body[i + 1].text;
                } else right = body[i + 1].text;
                out.back().text += right;
                ++i;
                continue;
            }
            if (t.kind == PpTok::Id && !m->params.empty()) {
                bool bound = false;
                for (std::size_t p = 0; p < m->params.size() && p < args.size(); ++p)
                    if (m->params[p] == t.text) {
                        std::vector<PpTok> ex;
                        Expand(args[p], ex, depth + 1, blue);
                        for (auto& x : ex) {
                            x.nl = x.nl || t.nl;
                            out.push_back(x);
                        }
                        bound = true;
                        break;
                    }
                if (bound) continue;
                if (m->variadic && t.text == "__VA_ARGS__") {
                    for (std::size_t p = static_cast<std::size_t>(m->params.size()); p < args.size(); ++p) {
                        std::vector<PpTok> ex;
                        Expand(args[p], ex, depth + 1, blue);
                        for (auto& x : ex) out.push_back(x);
                    }
                    continue;
                }
            }
            out.push_back(t);
        }
        body = out;
    }

    // ---- #if expression evaluation (a tiny constant folder over the token list)
    bool Eval(const std::vector<PpTok>& line, std::size_t from, std::size_t to, int depth);
};

}  // namespace
}  // namespace reshade_fx
