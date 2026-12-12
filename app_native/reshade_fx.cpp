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

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <lodepng.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <map>
#include <sys/stat.h>
#include <functional>
#include <set>
#include <stack>
#include <set>
#include <stack>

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

// (the type-word table, shared: declared here, defined once below the Parser)
bool FxIsType(const std::string& w);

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
        // (ReShade's own predefined set: the corpus's files read these and the
        //  preprocessor must not leave them symbolic - Deband's BUFFER_COLOR_BIT_DEPTH
        //  reached the driver as a bare identifier)
        hidden_["BUFFER_COLOR_BIT_DEPTH"] = Body("8");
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

    // the picture's size. The BUFFER_* macros stay SYMBOLIC (undefined as numbers): the
    // size is only known at Enhance time, and folding them to a number poisoned every
    // static that used them ('1.0 / 0' in the CAS proof). The emitter reads the symbolic
    // names and wires them to the __fx_pic_size/__fx_pic_texel uniforms instead.
    void SetBufferSize(int w, int h) {
        w_ = w, h_ = h;
        hidden_.erase("BUFFER_WIDTH");
        hidden_.erase("BUFFER_HEIGHT");
        hidden_.erase("BUFFER_RCP_WIDTH");
        hidden_.erase("BUFFER_RCP_HEIGHT");
    }

    // run one file to fully-preprocessed TOKENS (the #includes spliced in place - the
    // directive handling happens in this stream, never re-lexed from text)
    std::vector<PpTok> RunTokens(const std::string& file, const std::string& src, int depth = 0) {
        return RunStream(file, src, depth);
    }
    // (the parser runs on THESE - a text render would glue numbers to parens and re-split
    //  the tokens the preprocessor already got right)
    std::string Run(const std::string& file, const std::string& src, int depth = 0) {
        const std::vector<PpTok> out = RunStream(file, src, depth);
        std::string text;
        for (const auto& tok : out) {
            if (!text.empty()) text += ' ';
            text += tok.text;
        }
        return text;
    }
    std::vector<PpTok> RunStream(const std::string& file, const std::string& src, int depth = 0) {
        if (depth > 16) { Say(file + ": the includes nest too deep (a loop?)"); return {}; }
        file_ = file;
        std::vector<PpTok> t = PpLex(src);
        std::vector<PpTok> out;
        struct Cond { bool active; bool taken; bool parent; };
        std::vector<Cond> conds;
        const auto active = [&]() { return conds.empty() || conds.back().active; };
        std::size_t pos = 0;
        while (pos < t.size() || !include_stream_.empty()) {
            // (an #include's tokens splice here: the included text continues the stream)
            if (pos >= t.size() && !include_stream_.empty()) {
                t.insert(t.begin() + pos, include_stream_.begin(), include_stream_.end());
                include_stream_.clear();
                continue;
            }
            const bool line_start = pos == 0 || t[pos].nl;   // (the LEXER sets nl on the token AFTER the newline: the directive itself)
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
                // A MACRO CALL NEEDS ITS '(' IN THE SAME PIECE: the token stream is fed
                // to Expand in ONE span (a function-like macro's name and its '(' are
                // adjacent tokens - a per-token feed made every call look nameless)
                std::size_t span_end = pos + 1;
                if (t[pos].kind == PpTok::Id) {
                    // a namespace chain or a call: include the '::' parts and one paren
                    // group... conservative: through the matching ')' if the very next
                    // token is '(' - a macro call or a plain call both re-expand safely
                    if (span_end < t.size() && t[span_end].text == "::") { /* rare in bodies */ }
                    if (span_end < t.size() && t[span_end].kind == PpTok::Punct && t[span_end].text == "(") {
                        // the span must NOT jump over a DIRECTIVE ('#' at a line start):
                        // the lerp( ... ) that spans an #if would swallow its body RAW
                        // and the macros inside never expand (the MBSD proof)
                        int depth2 = 0;
                        while (span_end < t.size()) {
                            const std::string& x2 = t[span_end].text;
                            if (x2 == "(") ++depth2;
                            else if (x2 == ")") { --depth2; ++span_end; if (depth2 == 0) break; continue; }
                            else if (x2 == "#" && t[span_end].nl) { span_end = pos + 1; break; }
                            ++span_end;
                        }
                    }
                }
                // the DECLARATION-NAME RULE: an identifier right after a decl keyword
                // ('uniform', 'static', 'texture', 'sampler', 'technique') or a type word
                // is a NAME, not a macro use - the corpus's own '#define AspectRatio' at
                // the top of a configs file must not rewrite the static's name later in
                // the file when the single-pass C order would not have it there yet.
                std::vector<PpTok> piece(t.begin() + pos, t.begin() + span_end);
                std::vector<PpTok> ex;
                static const std::set<std::string> kDeclWords = {"uniform", "static", "texture",
                    "sampler", "sampler2D", "technique", "struct", "namespace"};
                bool prev_is_decl = false;
                if (!out.empty() && out.back().kind == PpTok::Id) {
                    const std::string& p = out.back().text;
                    if (kDeclWords.count(p) || FxIsType(p)) prev_is_decl = true;
                }
                if (prev_is_decl && piece[0].kind == PpTok::Id && span_end == pos + 1) {
                    // (only the FIRST id after the decl word is the name; a call-shaped
                    //  token still expands - it is a use, not a declaration)
                    out.push_back(piece[0]);
                } else {
                    Expand(piece, ex, 0, "");
                    for (auto& x : ex) {
                        x.nl = x.nl || t[pos].nl;
                        out.push_back(x);
                    }
                }
                pos = span_end;
                continue;
            }
            ++pos;
        }
        if (!conds.empty()) Say(file_ + ": an #if with no #endif");
        return out;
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
        sub.SetBufferSize(0, 0);
        // the included file's TOKENS splice in place - no text, no re-lex, so a directive
        // at the include's first line is still a directive (the bug the probe exposed)
        const std::vector<PpTok> inc_toks = sub.RunStream(name, src, depth + 1);
        hidden_ = sub.hidden_;
        macros = sub.macros;
        once_ = sub.once_;
        stack_ = sub.stack_;
        include_stream_.insert(include_stream_.end(), inc_toks.begin(), inc_toks.end());
    }

    std::vector<PpTok> include_stream_;   // the included file's tokens, spliced at the directive

    // ---- the expansion
    void Expand(const std::vector<PpTok>& in, std::vector<PpTok>& out, int depth,
                const std::string& blue) {
        if (depth > 32) { Say(file_ + ": the macros expand too far (a loop?)"); return; }
        for (std::size_t i = 0; i < in.size(); ++i) {
            const PpTok& tok = in[i];
            if (tok.kind != PpTok::Id) {
                out.push_back(tok);
                continue;
            }
            // (an Id at a line start still expands: a directive would begin with '#',
            //  and the directive lines were consumed by the walk before this piece - the
            //  old '|| tok.nl' skip left 'MBSDThreshold);' at its line start raw and the
            //  driver saw an undeclared identifier - the TemporalFilter proof)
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

    // ---- #if expression evaluation: defined()/exists()/names -> 0/1, the C operator
    // precedence, integer math (the body: the precedence climbing below)
    bool Eval(const std::vector<PpTok>& line, std::size_t from, std::size_t to, int depth) {
        struct V { int64_t v = 0; bool is_op = false; std::string op; };
        std::vector<V> vals;
        for (std::size_t k = from; k < to && k < line.size();) {
            const PpTok& t = line[k];
            if (t.kind == PpTok::Id && t.text == "defined") {
                ++k;
                std::string name;
                if (k < line.size() && line[k].text == "(") {
                    ++k;
                    if (k < line.size() && line[k].kind == PpTok::Id) name = line[k++].text;
                    if (k < line.size() && line[k].text == ")") ++k;
                } else if (k < line.size() && line[k].kind == PpTok::Id) name = line[k++].text;
                const bool has = macros.count(name) || hidden_.count(name);
                vals.push_back({has ? 1 : 0, false, ""});
                continue;
            }
            if (t.kind == PpTok::Id && t.text == "exists") {
                ++k;
                if (k < line.size() && line[k].text == "(") {
                    ++k;
                    std::string f;
                    if (k < line.size() && line[k].kind == PpTok::Str) f = line[k++].text;
                    if (k < line.size() && line[k].text == ")") ++k;
                    vals.push_back({FindFile(f).empty() ? 0 : 1, false, ""});
                } else vals.push_back({0, false, ""});
                continue;
            }
            if (t.kind == PpTok::Id) {
                const PpMacro* m = nullptr;
                if (Find(t.text, m) && !m->body.empty()) {
                    std::vector<PpTok> ex;
                    Expand(m->body, ex, depth + 1, t.text);
                    int64_t v = 0;
                    for (const auto& x : ex)
                        if (x.kind == PpTok::Num) { v = std::strtoll(x.text.c_str(), nullptr, 0); break; }
                    vals.push_back({v, false, ""});
                } else vals.push_back({0, false, ""});
                ++k;
                continue;
            }
            if (t.kind == PpTok::Num) {
                vals.push_back({(int64_t)std::strtoll(t.text.c_str(), nullptr, 0), false, ""});
                ++k;
                continue;
            }
            vals.push_back({0, true, t.text});
            ++k;
        }
        static const char* kPrec[][4] = {{"||"}, {"&&"}, {"|"}, {"^"}, {"&"},
                                         {"==", "!="}, {"<", ">", "<=", ">="},
                                         {"<<", ">>"}, {"+", "-"}, {"*", "/", "%"}};
        std::function<int64_t(std::size_t&, int)> flat = [&](std::size_t& k, int level) -> int64_t {
            std::function<int64_t()> prim;
            prim = [&]() -> int64_t {
                if (k >= vals.size()) return 0;
                if (!vals[k].is_op) return vals[k++].v;
                const std::string& x = vals[k].op;
                if (x == "!") { ++k; return prim() == 0 ? 1 : 0; }
                if (x == "-") { ++k; return -prim(); }
                if (x == "~") { ++k; return ~prim(); }
                if (x == "(") {
                    ++k;
                    const int64_t r = flat(k, 0);
                    if (k < vals.size() && vals[k].is_op && vals[k].op == ")") ++k;
                    return r;
                }
                ++k;
                return 0;
            };
            if (level >= 10) return prim();
            int64_t l = flat(k, level + 1);
            while (k < vals.size() && vals[k].is_op) {
                const std::string& op = vals[k].op;
                bool match = false;
                for (int q = 0; q < 4 && kPrec[level][q]; ++q)
                    if (op == kPrec[level][q]) { match = true; break; }
                if (!match) break;
                ++k;
                const int64_t r = flat(k, level + 1);
                if (op == "||") l = (l || r) ? 1 : 0;
                else if (op == "&&") l = (l && r) ? 1 : 0;
                else if (op == "|") l |= r;
                else if (op == "^") l ^= r;
                else if (op == "&") l &= r;
                else if (op == "==") l = l == r ? 1 : 0;
                else if (op == "!=") l = l != r ? 1 : 0;
                else if (op == "<=") l = l <= r ? 1 : 0;
                else if (op == ">=") l = l >= r ? 1 : 0;
                else if (op == "<") l = l < r ? 1 : 0;
                else if (op == ">") l = l > r ? 1 : 0;
                else if (op == "<<") l <<= r;
                else if (op == ">>") l >>= r;
                else if (op == "+") l += r;
                else if (op == "-") l -= r;
                else if (op == "*") l *= r;
                else if (op == "/") l = r != 0 ? l / r : 0;
                else if (op == "%") l = r != 0 ? l % r : 0;
            }
            return l;
        };
        std::size_t k0 = 0;
        return flat(k0, 0) != 0;
    }
};

}  // namespace
}  // namespace reshade_fx

// ==================================================================================================
// PART 2 - THE PARSER: the preprocessed stream -> the model + an AST of the shader functions
//
// The forms the corpus proved (and this parser takes):
//   uniform float Vibrance < ui_type = "slider"; ui_min = 0.0; ... > = 0.15;
//   uniform float Timer < source = "timer"; >;                    (the source semantics)
//   static const float2 pix = float2(BUFFER_RCP_WIDTH, BUFFER_RCP_HEIGHT);
//   texture MotVectTexVort { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = "RG16F"; };
//   sampler sMotVectTexVort { Texture = MotVectTexVort; };          (both <> and {} forms)
//   namespace Deferred { ... }                                      (recursive, name-qualified)
//   void PostProcessVS(float4 vpos : SV_Position, out float2 texcoord : TEXCOORD0) { ... }
//   float4 MyPass(float4 vpos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target { ... }
//   technique Vibrance { pass { VertexShader = PostProcessVS; PixelShader = VibrancePass; } }
//   (RenderTarget0..7 = <texture>; ClearRenderTargets; the blend/stencil rows parsed)
//   struct S { float a; float2 b; };  arrays: float weights[8] = {...};  #define LDepth ReShade::GetLinearizedDepth
//
// The AST keeps the FUNCTION BODIES as token ranges (the emitter re-walks them in part 3 -
// a full expression tree is not needed: the bodies are near-GLSL already, and the emitter's
// job is the systematic rewrites: types, semantics, intrinsics, in/out, the uniform uses).
// (the reshade_fx namespace REOPENED here: the parser uses the header's model types)
namespace reshade_fx {
namespace {

struct ParserTok {
    enum K { End, Id, Num, Str, Punct } kind = End;
    std::string text;
};

// the parser's lexer over the PREPROCESSED text (numbers whole, strings whole, the
// annotation <> handled at its site; the rest punctuation - single chars suffice here now
// that the preprocessor has already applied its own multi-char set)
std::vector<ParserTok> Lex2(const std::string& src) {
    std::vector<ParserTok> out;
    std::size_t i = 0;
    auto push = [&](ParserTok::K k, std::string t) {
        ParserTok t2; t2.kind = k; t2.text = std::move(t); out.push_back(std::move(t2));
    };
    while (i < src.size()) {
        const char c = src[i];
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') { ++i; continue; }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') ++i;
            continue;
        }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) ++i;
            i += 2;
            continue;
        }
        if (std::isalpha((unsigned char)c) || c == '_') {
            std::string t;
            while (i < src.size() && (std::isalnum((unsigned char)src[i]) || src[i] == '_')) t += src[i++];
            push(ParserTok::Id, std::move(t));
            continue;
        }
        if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < src.size() && std::isdigit((unsigned char)src[i + 1]))) {
            std::string t;
            while (i < src.size() && (std::isalnum((unsigned char)src[i]) || src[i] == '.' ||
                   ((src[i] == '+' || src[i] == '-') && !t.empty() && (t.back() == 'e' || t.back() == 'E'))))
                t += src[i++];
            push(ParserTok::Num, std::move(t));
            continue;
        }
        if (c == '"') {
            ++i;
            std::string t;
            while (i < src.size() && src[i] != '"' && src[i] != '\n') {
                if (src[i] == '\\' && i + 1 < src.size()) {
                    const char n = src[i + 1];
                    if (n == 'n') t += '\n';
                    else if (n == '0') t += '\0';
                    else if (n == 't') t += '\t';
                    else { t += n; }
                    i += 2;
                    continue;
                }
                t += src[i++];
            }
            if (i < src.size() && src[i] == '"') ++i;
            push(ParserTok::Str, std::move(t));
            continue;
        }
        static const char* kMulti[] = {"<<=", ">>=", "<<", ">>", "<=", ">=", "==", "!=", "&&", "||",
                                      "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
                                      "::", "->", "##", nullptr};
        bool hit = false;
        for (int k = 0; kMulti[k]; ++k) {
            const std::size_t n = std::strlen(kMulti[k]);
            if (src.compare(i, n, kMulti[k]) == 0) {
                push(ParserTok::Punct, kMulti[k]);
                i += n;
                hit = true;
                break;
            }
        }
        if (!hit) {
            push(ParserTok::Punct, std::string(1, c));
            ++i;
        }
    }
    return out;
}

// what a parsed function's body keeps: the token range in the file's token list (the emitter
// walks it with its own scope)
struct FxParam {
    std::string type;         // float4, float, int...
    std::string name;
    std::string semantic;    // SV_Position, TEXCOORD0...
    bool in_ = true, out_ = false;   // in (default), out, inout
    bool array = false;              // 'float x[4]' - an array param
};
struct FxFunction {
    std::string ret;
    std::string ret_semantic;   // SV_Target...
    std::string name;
    std::vector<FxParam> params;
    std::size_t body0 = 0, body1 = 0;   // the token range [body0, body1)
    bool used_as_pass = false;
    std::string queue;          // the emission order's queue (an SCC-free topological by calls)
};
struct FxTexture {
    std::string name;
    std::string width = "BUFFER_WIDTH", height = "BUFFER_HEIGHT";   // annotation texts (literal or macro)
    std::string format = "RGBA8";
    int mips = 1;
    bool back_buffer = false;    // 'texture X : COLOR;' - the picture itself, bound read-only
    bool depth_stand_in = false; // 'texture X : DEPTH;' - the depth stand-in (no depth buffer:
                                 // the picture itself; the technique's status line says it)
    std::string file;            // <source="name.png">: a picture from the fx folder (LUT.fx's
                                 // lut.png, crosire's FontAtlas) - loaded RGBA at build time
};
struct FxSampler {
    std::string name;
    std::string texture;     // the texture it reads ("" : the back buffer)
    int unit = -1;           // the GL texture unit the runtime binds it to (assigned at load)
};
struct FxPass {
    std::string vs, ps;         // the function names (PostProcessVS the shim's own)
    std::vector<std::string> rt;   // RenderTarget0..N ("" entries: the back buffer)
    bool clear_targets = false;
    bool generate_mips = false;
};
struct FxTechniqueAst {
    std::string name;
    std::vector<FxPass> passes;
};

// the type-word table (the emitter's and the parser's shared one)
bool FxIsType(const std::string& w) {
    static const std::set<std::string> kT = {"void", "bool", "int", "uint", "float", "half",
        "double", "float2", "float3", "float4", "int2", "int3", "int4", "bool2", "bool3",
        "bool4", "half2", "half3", "half4", "float2x2", "float3x3", "float4x4", "vector",
        "matrix"};
    return kT.count(w) > 0;
}

// the parser itself, over one file's preprocessed text
class Parser {
public:
    Parser(const std::string& file, std::vector<ParserTok> toks,
           std::vector<std::string>& log)
        : file_(file), t_(std::move(toks)), log_(log) {}

    bool Run(Model& model, int file_index) {
        bool ok = true;
        while (pos_ < t_.size()) {
            const std::string& w = t_[pos_].text;
            if (w == "uniform") { if (!ParseUniform(model, file_index)) ok = false; }
            else if (w == "texture") { if (!ParseTexture()) ok = false; }
            else if (w == "sampler2D" || w == "sampler") { if (!ParseSampler()) ok = false; }
            else if (w == "namespace") { if (!ParseNamespace()) ok = false; }
            else if (w == "struct") { if (!ParseStruct()) ok = false; }
            else if (w == "technique") { if (!ParseTechnique(model, file_index)) ok = false; }
            else if (w == "static" || w == "const" || w == "static const" ||
                     IsTypeWord(w) || t_[pos_].kind == ParserTok::Num ||
                     (t_[pos_].kind == ParserTok::Punct && (w == ";" || w == "#"))) {
                if (!ParseGlobalVarOrFunction()) ok = false;
            } else if (w == "}" && !namespace_stack_.empty()) {
                namespace_stack_.pop_back();   // (the namespace's close: the names go plain again)
                ++pos_;
            } else {
                std::string ctx, before;
                for (int k = 1; k <= 4 && pos_ + (std::size_t)k < t_.size(); ++k) ctx += " " + t_[pos_ + k].text;
                for (int k = 1; k <= 8 && pos_ >= (std::size_t)k; ++k) before = t_[pos_ - k].text + " " + before;
                Say(file_ + ": '" + w + "' unexpected | BEFORE: " + before + "| AFTER:" + ctx);
                ++pos_;   // (skip a stray token; one is not the whole file)
            }
        }
        return ok;
    }

    std::vector<FxFunction> functions;
    std::vector<FxTexture> textures;
    std::vector<FxSampler> samplers;
    std::vector<FxTechniqueAst> techniques;

private:
    std::string file_;
    std::vector<ParserTok> t_;
    std::vector<std::string>& log_;
    std::size_t pos_ = 0;
    std::vector<std::string> namespace_stack_;
    std::map<std::string, std::string> types_;   // struct defs + the builtins

    void Say(const std::string& line) { log_.push_back(line); }

    static bool IsTypeWord(const std::string& w) { return FxIsType(w); }   // (ONE table)

    std::string Qualify(const std::string& name) const {
        std::string q;
        for (const auto& ns : namespace_stack_) q += ns + "::";
        return q + name;
    }

    void SkipParens() {   // at '(', through its ')'
        if (pos_ >= t_.size() || t_[pos_].text != "(") return;
        int depth = 0;
        while (pos_ < t_.size()) {
            if (t_[pos_].text == "(") ++depth;
            else if (t_[pos_].text == ")") {
                --depth;
                if (depth == 0) { ++pos_; return; }
            }
            ++pos_;
        }
    }

    void SkipBraces() {   // at '{', through its '}'
        if (pos_ >= t_.size() || t_[pos_].text != "{") return;
        int depth = 0;
        while (pos_ < t_.size()) {
            if (t_[pos_].text == "{") ++depth;
            else if (t_[pos_].text == "}") {
                --depth;
                if (depth == 0) { ++pos_; return; }
            }
            ++pos_;
        }
    }

    void SkipAngles() {   // at '<' (an annotation), through its '>'
        if (pos_ >= t_.size() || t_[pos_].text != "<") return;
        int depth = 0;
        while (pos_ < t_.size()) {
            const std::string& x = t_[pos_].text;
            if (x == "<") ++depth;
            else if (x == ">") {
                --depth;
                if (depth == 0) { ++pos_; return; }
            }
            ++pos_;
        }
    }

    std::map<std::string, std::string> ParseAnnotations() {
        std::map<std::string, std::string> out;
        if (pos_ >= t_.size() || t_[pos_].text != "<") return out;
        ++pos_;
        // name = value ; ... >   (values: "strings", numbers, true/false, { a, b } lists)
        while (pos_ < t_.size() && t_[pos_].text != ">") {
            if (t_[pos_].kind != ParserTok::Id) { ++pos_; continue; }
            const std::string key = t_[pos_++].text;
            std::string value;
            if (pos_ < t_.size() && t_[pos_].text == "=") {
                ++pos_;
                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Str) {
                    value = t_[pos_++].text;
                } else if (pos_ < t_.size() && t_[pos_].text == "{") {
                    int d = 0;
                    while (pos_ < t_.size()) {
                        const std::string& x = t_[pos_].text;
                        if (x == "{") ++d;
                        else if (x == "}") { --d; ++pos_; if (d == 0) break; continue; }
                        value += x;
                        ++pos_;
                    }
                } else {
                    while (pos_ < t_.size() && t_[pos_].text != ";" && t_[pos_].text != ">") {
                        value += t_[pos_].text;
                        ++pos_;
                    }
                }
            }
            out[key] = value;
            while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
        }
        if (pos_ < t_.size() && t_[pos_].text == ">") ++pos_;
        return out;
    }

    bool ParseUniform(Model& model, int file_index) {
        ++pos_;   // 'uniform'
        if (pos_ >= t_.size()) return false;
        const std::string type = t_[pos_++].text;
        if (pos_ >= t_.size()) return false;
        const std::string name = Qualify(t_[pos_++].text);
        std::string semantic;
        if (pos_ < t_.size() && t_[pos_].text == ":") {
            ++pos_;
            if (pos_ < t_.size()) semantic = t_[pos_++].text;
        }
        std::map<std::string, std::string> ann = ParseAnnotations();
        std::string init;
        if (pos_ < t_.size() && t_[pos_].text == "=") {
            ++pos_;
            while (pos_ < t_.size() && t_[pos_].text != ";") {
                if (t_[pos_].kind == ParserTok::Str) init += "\"" + t_[pos_].text + "\"";
                else init += t_[pos_].text;
                ++pos_;
            }
        }
        if (pos_ < t_.size()) ++pos_;   // the ';'
        // the model row (the UI annotations) - and the SOURCE semantics the runtime feeds
        if (!semantic.empty()) {
            sources_.push_back({name, semantic, type});
            return true;   // (not a UI row: the runtime feeds it)
        }
        if (!ann.empty() || type[0] != 'f' || type != "float") {
            Uniform u;
            u.name = name;
            u.label = ann.count("ui_label") ? ann["ui_label"] : name;
            u.category = ann.count("ui_category") ? ann["ui_category"] : "";
            u.ui = ann.count("ui_type") ? ann["ui_type"] : "input";
            u.tooltip = ann.count("ui_tooltip") ? ann["ui_tooltip"] : "";
            u.text = ann.count("ui_text") ? ann["ui_text"] : "";
            u.type = type[0] == 'i' || type[0] == 'u' ? 'i' : (type[0] == 'b' ? 'b' : 'f');
            u.components = type.size() >= 2 && std::isdigit((unsigned char)type[type.size() - 1])
                               ? type[type.size() - 1] - '0' : 1;
            if (u.components < 1 || u.components > 4) u.components = 1;
            u.minv = ann.count("ui_min") ? (float)std::atof(ann["ui_min"].c_str()) : 0;
            u.maxv = ann.count("ui_max") ? (float)std::atof(ann["ui_max"].c_str()) : 0;
            u.step = ann.count("ui_step") ? (float)std::atof(ann["ui_step"].c_str()) : 0;
            u.hidden = ann.count("ui_type") && ann["ui_type"] == "button" && !ann.count("ui_text");
            u.noreset = ann.count("ui_type") && (ann["ui_type"] == "button" || ann.count("ui_text"));
            // ui_items: '"one\0two\0"' -> the items (Str already unescaped the \0)
            if (ann.count("ui_items")) {
                std::string items = ann["ui_items"];
                std::string cur;
                for (char c : items) {
                    if (c == '\0') { u.items.push_back(cur); cur.clear(); }
                    else cur += c;
                }
                if (!cur.empty()) u.items.push_back(cur);
            }
            // the default: the initializer (a constant), else the min, else 0
            if (!init.empty()) {
                ParseDefault(init, &u);
            } else if (u.minv != 0) {
                u.f[0] = u.minv; u.i[0] = (int)u.minv;
            }
            u.file = file_index;
            model.uniforms.push_back(std::move(u));
        }
        return true;
    }

    void ParseDefault(const std::string& init, Uniform* u) {
        // a constant initializer: scalar, vector ctor, or an {a, b} list
        std::vector<std::string> parts;
        std::string cur;
        int d = 0;
        for (char c : init) {
            if (c == '(' || c == '{') ++d;
            if (c == ')' || c == '}') --d;
            if ((c == ',' || c == ';') && d == 0) { parts.push_back(cur); cur.clear(); continue; }
            cur += c;
        }
        parts.push_back(cur);
        int k = 0;
        for (const auto& p : parts) {
            std::string x = p;
            // strip the ctor head: 'float4 ( ' or '{ ' forms
            const std::size_t at = x.find_first_of("({");
            if (at != std::string::npos) x = x.substr(at + 1);
            // (the numbers may carry f/u suffixes)
            float v = (float)std::atof(x.c_str());
            if (k < 4) { u->f[k] = v; u->i[k] = (int)std::strtol(x.c_str(), nullptr, 10); }
            ++k;
        }
    }

    // the {...} annotation body: Name = value ; ... } (NGLighting's form)
    std::map<std::string, std::string> ParseBraceAnnotations() {
        std::map<std::string, std::string> out;
        ++pos_;   // '{'
        while (pos_ < t_.size() && t_[pos_].text != "}") {
            if (t_[pos_].kind != ParserTok::Id) { ++pos_; continue; }
            const std::string key = t_[pos_++].text;
            std::string value;
            if (pos_ < t_.size() && t_[pos_].text == "=") {
                ++pos_;
                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Str) {
                    value = t_[pos_].text;
                    ++pos_;
                } else {
                    while (pos_ < t_.size() && t_[pos_].text != ";" && t_[pos_].text != "}") {
                        value += t_[pos_].text;
                        ++pos_;
                    }
                }
            }
            out[key] = value;
            while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
        }
        if (pos_ < t_.size()) ++pos_;   // '}'
        return out;
    }

    bool ParseTexture() {
        ++pos_;   // 'texture'
        if (pos_ >= t_.size()) return false;
        FxTexture tex;
        tex.name = Qualify(t_[pos_++].text);
        // the semantic form: 'texture Name : COLOR;' (the screen's own buffer bound to it;
        // DEPTH: the depth stand-in - the runtime binds the same picture, the status says so)
        std::string semantic;
        if (pos_ < t_.size() && t_[pos_].text == ":") {
            ++pos_;
            if (pos_ < t_.size()) { semantic = t_[pos_].text; ++pos_; }
            while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
            if (semantic == "COLOR") tex.back_buffer = true;
            if (semantic == "DEPTH") tex.depth_stand_in = true;
            textures.push_back(std::move(tex));
            return true;
        }
        // the annotation forms, and they COMBINE: 'texture X <source="..."> { Width = ...; };'
        // (NGLighting's BlueNoise line - the <...> carries the source, the {...} the states)
        std::map<std::string, std::string> ann;
        if (pos_ < t_.size() && t_[pos_].text == "<") ann = ParseAnnotations();
        while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;   // (a stray ';' between the two)
        if (pos_ < t_.size() && t_[pos_].text == "{") {
            std::map<std::string, std::string> brace = ParseBraceAnnotations();
            for (const auto& kv : brace) ann[kv.first] = kv.second;
        }
        if (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
        if (ann.count("Width")) tex.width = ann["Width"];
        if (ann.count("Height")) tex.height = ann["Height"];
        if (ann.count("Format")) tex.format = ann["Format"];
        if (ann.count("MipLevels")) tex.mips = std::atoi(ann["MipLevels"].c_str());
        if (ann.count("source")) tex.file = ann["source"];
        textures.push_back(std::move(tex));
        return true;
    }

    bool ParseSampler() {
        ++pos_;   // 'sampler2D' | 'sampler'
        if (pos_ >= t_.size()) return false;
        FxSampler s;
        s.name = Qualify(t_[pos_++].text);
        std::map<std::string, std::string> ann;
        if (pos_ < t_.size() && t_[pos_].text == "<") ann = ParseAnnotations();
        else if (pos_ < t_.size() && t_[pos_].text == "{") {
            ++pos_;
            while (pos_ < t_.size() && t_[pos_].text != "}") {
                if (t_[pos_].kind != ParserTok::Id) { ++pos_; continue; }
                const std::string key = t_[pos_++].text;
                std::string value;
                if (pos_ < t_.size() && t_[pos_].text == "=") {
                    ++pos_;
                    while (pos_ < t_.size() && t_[pos_].text != ";" && t_[pos_].text != "}") {
                        if (t_[pos_].kind == ParserTok::Str) value = t_[pos_].text;
                        else value += t_[pos_].text;
                        ++pos_;
                    }
                }
                ann[key] = value;
                while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
            }
            if (pos_ < t_.size()) ++pos_;   // '}'
        }
        if (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
        if (ann.count("Texture")) s.texture = ann["Texture"];
        samplers.push_back(std::move(s));
        return true;
    }

    bool ParseNamespace() {
        ++pos_;   // 'namespace'
        if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) {
            namespace_stack_.push_back(t_[pos_++].text);
            if (pos_ < t_.size() && t_[pos_].text == "{") ++pos_;
            return true;   // (the names inside are qualified until the matching '}')
        }
        return false;
    }

    bool ParseStruct() {
        ++pos_;   // 'struct'
        if (pos_ >= t_.size()) return false;
        const std::string name = t_[pos_++].text;
        types_[name] = "struct";
        if (pos_ < t_.size() && t_[pos_].text == "{") {
            ++pos_;
            // the fields: 'type name [N] ;' until '}'
            while (pos_ < t_.size() && t_[pos_].text != "}") {
                if (t_[pos_].text == ";") { ++pos_; continue; }
                std::string ftype = t_[pos_].text;
                ++pos_;
                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) {
                    struct_fields_[name].push_back({ftype, t_[pos_].text});
                    ++pos_;
                }
                while (pos_ < t_.size() && t_[pos_].text != ";" && t_[pos_].text != "}") ++pos_;
            }
            if (pos_ < t_.size()) ++pos_;   // '}'
        }
        if (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
        return true;
    }

    bool ParseTechnique(Model& model, int file_index) {
        ++pos_;   // 'technique'
        if (pos_ >= t_.size()) return false;
        FxTechniqueAst tech;
        tech.name = Qualify(t_[pos_++].text);
        if (pos_ < t_.size() && t_[pos_].text == "<") (void)ParseAnnotations();   // the ui_ ones (read, not needed in the AST)
        if (pos_ < t_.size() && t_[pos_].text == "{") {
            ++pos_;
            while (pos_ < t_.size() && t_[pos_].text != "}") {
                if (t_[pos_].text != "pass") {
                    if (t_[pos_].text == ";") ++pos_;
                    else ++pos_;   // (a stray token inside the technique: skipped)
                    continue;
                }
                ++pos_;   // 'pass'
                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) ++pos_;   // the optional name
                FxPass p;
                if (pos_ < t_.size() && t_[pos_].text == "{") {
                    ++pos_;
                    while (pos_ < t_.size() && t_[pos_].text != "}") {
                        if (t_[pos_].kind != ParserTok::Id) { ++pos_; continue; }
                        const std::string key = t_[pos_++].text;
                        if (pos_ < t_.size() && t_[pos_].text == "=") {
                            ++pos_;
                            if (key == "VertexShader" || key == "PixelShader") {
                                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) {
                                    if (key == "VertexShader") p.vs = t_[pos_].text;
                                    else p.ps = t_[pos_].text;
                                }
                                ++pos_;
                            } else if (key == "RenderTarget") {
                                if (pos_ < t_.size()) {
                                    while (p.rt.size() < 1) p.rt.push_back("");
                                    p.rt[0] = t_[pos_].text;
                                    ++pos_;
                                }
                            } else if (key.rfind("RenderTarget", 0) == 0) {
                                const int idx = key[12] == '0' ? 0 : std::atoi(key.c_str() + 12);
                                while ((int)p.rt.size() <= idx) p.rt.push_back("");
                                if (pos_ < t_.size()) {
                                    p.rt[idx] = t_[pos_].text;
                                    ++pos_;
                                }
                            } else if (key == "ClearRenderTargets") {
                                p.clear_targets = true;
                                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) ++pos_;
                            } else if (key == "GenerateMipMaps") {
                                p.generate_mips = true;
                                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) ++pos_;
                            } else {
                                // the blend/stencil rows: parsed, skipped (the runtime logs one line)
                                while (pos_ < t_.size() && t_[pos_].text != ";" && t_[pos_].text != "}") ++pos_;
                            }
                        }
                        while (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;
                    }
                    if (pos_ < t_.size()) ++pos_;   // '}'
                }
                tech.passes.push_back(std::move(p));
            }
            if (pos_ < t_.size()) ++pos_;   // '}'
        }
        techniques.push_back(std::move(tech));
        // the model's row
        Technique m;
        m.name = techniques.back().name;
        m.label = m.name;
        m.file = file_index;
        m.enabled = 0;
        m.passes = 0;
        // (2.1.2) '' until built or failed: BuildFile fills 'N pass(es) ready' or the
        //  compiler's words - 'not run yet' made the 2.1.1 lazy trigger dead (it looked
        //  for an empty status) and every row showed as a failure on the page
        m.status = techniques.back().passes.empty() ? "no passes" : "";
        model.techniques.push_back(std::move(m));
        return true;
    }

    bool ParseGlobalVarOrFunction() {
        // 'static const TYPE name ...' or 'TYPE name (' (a function) or 'TYPE name = ...;'
        if (t_[pos_].text == "static" || t_[pos_].text == "const") {
            ++pos_;
            if (pos_ < t_.size() && t_[pos_].text == "const") ++pos_;   // 'static const'
            return ParseGlobalVarOrFunction();
        }
        if (pos_ >= t_.size()) return false;
        const std::string type = t_[pos_].text;
        if (!IsTypeWord(type) && !types_.count(type)) { ++pos_; return true; }   // (skipped)
        ++pos_;
        if (pos_ >= t_.size()) return false;
        const std::string name = t_[pos_++].text;
        // the array: 'name [ N ]' - a static array's initializer list is kept for the emitter
        if (pos_ < t_.size() && t_[pos_].text == "[") {
            ++pos_;
            int n = 1;
            if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Num) {
                n = std::atoi(t_[pos_++].text.c_str());
            }
            if (pos_ < t_.size() && t_[pos_].text == "]") ++pos_;
            // '=' then the list, then ';' - kept as one global (the emitter re-emits it)
            std::string init;
            if (pos_ < t_.size() && t_[pos_].text == "=") {
                ++pos_;
                while (pos_ < t_.size() && t_[pos_].text != ";") {
                    init += t_[pos_].text;
                    ++pos_;
                }
            }
            if (pos_ < t_.size()) ++pos_;
            statics_.push_back({type, name, std::to_string(n), init});
            return true;
        }
        if (pos_ < t_.size() && t_[pos_].text == "(") {
            // a function
            FxFunction f;
            f.ret = type;
            f.name = Qualify(name);
            ++pos_;   // '('
            while (pos_ < t_.size() && t_[pos_].text != ")") {
                FxParam p;
                if (t_[pos_].text == "in") { ++pos_; }
                else if (t_[pos_].text == "out") { p.out_ = true; ++pos_; }
                else if (t_[pos_].text == "inout") { p.out_ = true; ++pos_; }
                if (pos_ < t_.size()) { p.type = t_[pos_++].text; }
                if (pos_ < t_.size() && t_[pos_].kind == ParserTok::Id) p.name = t_[pos_++].text;
                if (pos_ < t_.size() && t_[pos_].text == "[") { p.array = true; SkipParens2(); }
                if (pos_ < t_.size() && t_[pos_].text == ":") {
                    ++pos_;
                    if (pos_ < t_.size()) p.semantic = t_[pos_++].text;
                }
                f.params.push_back(std::move(p));
                if (pos_ < t_.size() && t_[pos_].text == ",") ++pos_;
            }
            if (pos_ < t_.size()) ++pos_;   // ')'
            if (pos_ < t_.size() && t_[pos_].text == ":") {
                ++pos_;
                if (pos_ < t_.size()) f.ret_semantic = t_[pos_++].text;
            }
            if (pos_ < t_.size() && t_[pos_].text == "{") {
                f.body0 = pos_ + 1;
                SkipBraces();   // (pos_ now points one PAST the body's closing '}')
                f.body1 = pos_ - 1;   // (the body's own tokens, without its closing brace)

            } else {
                f.body0 = f.body1 = 0;
                if (pos_ < t_.size() && t_[pos_].text == ";") ++pos_;   // a prototype
            }
            functions.push_back(std::move(f));
            return true;
        }
        // a scalar global: keep the initializer (the emitter emits it as a GLSL global)
        std::string init;
        if (pos_ < t_.size() && t_[pos_].text == "=") {
            ++pos_;
            while (pos_ < t_.size() && t_[pos_].text != ";") {
                if (t_[pos_].kind == ParserTok::Str) init += "\"" + t_[pos_].text + "\"";
                else init += t_[pos_].text;
                ++pos_;
            }
        }
        if (pos_ < t_.size()) ++pos_;   // ';'
        statics_.push_back({type, name, "0", init});
        return true;
    }

    void SkipParens2() {   // at '[', through its ']' (a small bracket skip for params)
        if (pos_ >= t_.size() || t_[pos_].text != "[") return;
        int depth = 0;
        while (pos_ < t_.size()) {
            if (t_[pos_].text == "[") ++depth;
            else if (t_[pos_].text == "]") {
                --depth;
                if (depth == 0) { ++pos_; return; }
            }
            ++pos_;
        }
    }

public:
    struct StaticVar { std::string type, name, count, init; };
    std::vector<StaticVar> statics_;
    struct SourceVar { std::string name, semantic, type; };
    std::vector<SourceVar> sources_;
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> struct_fields_;

    // (the emitter's queries - the call graph's edges)
    bool HasFunction(const std::string& name) const {
        for (const auto& f : functions) if (f.name == name) return true;
        return false;
    }
    const FxFunction* FindFunction(const std::string& name) const {
        for (const auto& f : functions) if (f.name == name) return &f;
        // (2.1.2) the namespace fallback: crosire's UIMask declares BackupPS inside
        //  'namespace UIMask' (the record: 'UIMask::BackupPS') but the pass's own
        //  PixelShader name is stored plain ('BackupPS') - the technique then failed
        //  with 'not found' and never built. A '::name' suffix match resolves it.
        for (const auto& f : functions)
            if (f.name.size() > name.size() &&
                f.name.compare(f.name.size() - name.size(), name.size(), name) == 0 &&
                f.name[f.name.size() - name.size() - 1] == ':')
                return &f;
        return nullptr;
    }
};

}  // namespace
}  // namespace reshade_fx

// ==================================================================================================
// PART 3 - THE GLSL ES 3.20 EMITTER + THE GL RUNTIME + THE PUBLIC API
//
// The emitter's rules, each one taught by the real compiler or the player's phone:
//   - NO space between a type word and '(' (2.0.0's bug: 'float (k)' - glslang's
//     'unsupported construction' error, the driver's own silent death)
//   - helpers before callers: the emission order is a call-graph topological sort (a
//     function's body is emitted only after everything it calls; recursion breaks the
//     cycle-detect and the function is declared ahead - a prototype)
//   - the semantics wired: SV_Position -> gl_FragCoord, TEXCOORD* -> the v_uv/v_uv2
//     varyings, SV_Target -> the out, SV_Depth -> gl_FragDepth
//   - the intrinsics translated: tex2D->texture, tex2Dlod->textureLod, tex2Dfetch->
//     texelFetch, tex2Dsize->textureSize, lerp->mix, saturate->clamp(x,0,1), mul(M,v)->
//     (v*M), frac->fract, ddx/ddy->dFdx/dFdy, rcp->(1.0/x), rsqrt->inversesqrt, any/all
//     kept, atan2(x,y)->atan(y,x), asdouble NOT (ES has none), renormalize not needed
//   - the uniform uses: a uniform reads as its own name; the runtime feeds the value per
//     pass; a source-semantic uniform (timer, framecount...) is fed from the runtime's
//     own clocks - a 'uniform float Timer < source="timer"; >' becomes a plain uniform
//     the runtime writes once a frame
//   - ReShade::BackBuffer is SAMPLER 0 (the runtime binds the picture); ReShade::
//     GetLinearizedDepth returns the stand-in depth (the picture's own luma - the panel
//     says so on the technique's line); ReShade::GetCursorPosition/virtoffset kept simple
//
// The runtime (all the 2.0.0 faults fixed):
//   - REAL info logs: INFO_LOG_LENGTH read, the log taken at length-1, NUL-terminated -
//     never the empty line the player's log showed four times
//   - NO copy when idle: the master toggle off, no technique enabled, or nothing loaded ->
//     Enhance() returns 0 before ONE GL call runs (their lag, gone)
//   - the serial gate: one Enhance a picture (the picture's GL name + size + the frame
//     serial); the framegen re-present costs nothing
//   - GLSave: every GL binding SDL's renderer owns is put back on every exit path
//   - the textures: the declared Format honored (RGBA8, RGBA16F, RG16F, R8, R32F mapped;
//     an unknown one falls back RGBA8 with one log line), Width/Height as the picture's
//     or an annotation's literal or a 2*BUFFER_WIDTH product form
//   - the samplers bound by unit; RenderTarget0..7 drawn as MRT (up to 4 - the Mali cap;
//     the rest parsed, logged, not built)
//   - the back buffer ping-pong: a pass with no RenderTarget draws to this frame's back
//     buffer; the NEXT pass reads the one before (ReShade's own rule)

// (PART 3's code: the emitter, the runtime, the API - appended below, INSIDE namespace reshade_fx)
// namespace reshade_fx { ... REOPENED ... }


// ==================================================================================================
// PART 3 - THE CODE (the design comment above holds every rule; this is the implementation)

namespace reshade_fx {
namespace {

// ------------------------------------------------------------------ the emission: one shader file

// the file's compiled form: the per-pass programs ready to run
struct PassProgram {
    GLuint program = 0;
    std::vector<std::string> uniforms;      // the uniform names in order (the locations cached)
    std::vector<GLint> locations;
    int rts = 0;                            // the MRT texture count (0: the back buffer)
    std::vector<std::string> rt_names;      // the technique's own textures it draws to
    bool clear_targets = false;
    std::string vs_name, ps_name;
};
struct TechniquePrograms {
    std::string name;
    int model_index = -1;
    std::vector<PassProgram> passes;
    bool ok = false;                          // every pass compiled + linked
    std::string status;
};

// ---- the emitter's own tables (the corpus + reference facts, hard-coded here once)

// an identifier's rewritten name: the '::'s -> '_'s (GLSL has no namespaces)
std::string FxFlat(const std::string& n) {
    // '::' -> ONE '_' ('ReShade::BackBuffer' -> 'ReShade_BackBuffer': the '__' form
    // collides with the helpers' own declaration and glslang reserves double underscores)
    std::string r;
    for (std::size_t i = 0; i < n.size(); ++i) {
        if (n[i] == ':') {
            if (i + 1 < n.size() && n[i + 1] == ':') ++i;
            r += '_';
        } else r += n[i];
    }
    return r;
}

// the GLSL reserved words the corpus uses as names (Deband's 'output' param)
std::string FxSafeName(const std::string& n) {
    static const std::set<std::string> kReserved = {"output", "input", "sample", "filter",
        "buffer", "common", "active", "asm", "cast", "union", "enum", "layout", "precision"};
    std::string flat = FxFlat(n);
    if (kReserved.count(flat)) return flat + "_";
    return flat;
}

// the HLSL intrinsic -> the GLSL one (the mapping the reference's semantics need)
std::string FxIntrinsic(const std::string& name, const std::vector<std::string>& args,
                        std::string* extra_head) {
    // (extra_head: a helper the emission needs once, up front)
    if (name == "lerp") return "mix";
    if (name == "frac") return "fract";
    if (name == "ddx") return "dFdx";
    if (name == "ddy") return "dFdy";
    if (name == "rcp") return "(1.0 / (" + (args.size() ? args[0] : "1.0") + "))";
    if (name == "rsqrt") return "inversesqrt";
    if (name == "saturate") return "clamp";
    if (name == "atan2") return "atan";   // (the GLSL atan(y, x) is the two-arg one)
    if (name == "tex2D") return "texture";
    if (name == "tex2Dlod") return "textureLod";
    if (name == "tex2Dfetch") return "texelFetch";
    if (name == "tex2Dsize") return "textureSize";
    if (name == "tex2Dgrad") return "textureGrad";
    if (name == "tex2Dgather") return "textureGather";
    if (name == "tex2Dgatheroffset") return "textureGatherOffset";
    if (name == "tex2Doffset") {   // (not a real intrinsic: a ReShade.fxh compat macro - the
        // corpus never calls it raw; the shim maps it to textureOffset)
        return "textureOffset";
    }
    if (name == "mul") {
        // mul(M, v): the HLSL row-major convention - the GLSL matrix is column-major, so
        // the arg order flips (the reference's rule for the port)
        return "__fx_mul";
    }
    if (name == "mad") return "__fx_mad";
    (void)extra_head;
    return "";
}

// the emitter: a function's token range -> GLSL text, with the systematic rewrites
class Emitter {
public:
    Emitter(const std::vector<ParserTok>& toks, const Parser& parser) : t_(toks), p_(parser) {}


    // one whole fragment shader: the preamble + the statics + the needed functions + main
    std::string EmitFragment(const FxFunction& ps, const std::set<std::string>& needed,
                             const std::vector<Uniform>& uniforms,
                             const std::vector<Parser::SourceVar>& sources,
                             const std::vector<FxSampler>& samplers,
                             const std::vector<Parser::StaticVar>& statics,
                             const std::map<std::string, std::string>& samplers_of) {
        std::string out;
        out += "#version 320 es\n";
        out += "precision highp float;\nprecision highp int;\n";
        // the source-semantic uniforms (the runtime feeds them): timer, framecount, random...
        for (const auto& sv : sources) {
            const std::string t = FxTypeToGlsl(sv.type);
            out += "uniform " + t + " " + FxFlat(sv.name) + ";\n";
        }
        // the UI uniforms (the values the panel holds). An INT uniform is declared FLOAT:
        // the HLSL-to-GLSL difference - the bodies mix them into float math and GLSL ES
        // rejects int/float mixes (the Levels proof); the runtime feeds the value anyway.
        for (const auto& u : uniforms) {
            if (u.type == 'b') out += "uniform bool " + FxSafeName(u.name) + ";\n";
            else if (u.components > 1) out += "uniform vec" + std::to_string(u.components) + " " + FxSafeName(u.name) + ";\n";
            else out += "uniform float " + FxSafeName(u.name) + ";\n";
        }
        // the samplers, each once: the file's own 'ReShade::BackBuffer' flattens to the
        // SAME name the helpers declare - the redefinition the CAS proof caught
        sampler_glsl_.clear();
        for (const auto& s : samplers) {
            const std::string flat = FxFlat(s.name);
            if (flat == "ReShade_BackBuffer") continue;   // (the helpers own it, unit 0)
            out += "uniform mediump sampler2D " + flat + ";\n";
            // (2.1.2) the BARE name of a namespaced sampler too: crosire's UIMask declares
            //  'sampler Backup' inside 'namespace UIMask' (the GLSL decl is
            //  UIMask_Backup) but the body's USE is plain ('tex2D(Backup, ...)') - the
            //  uniform went undeclared and the technique failed to build.
            if (s.name.rfind("::") != std::string::npos)
                sampler_glsl_[s.name.substr(s.name.rfind("::") + 2)] = flat;
        }
        // the statics: 'static const' globals re-emitted. A SYMBOLIC init (the BUFFER_*
        // names, kept symbolic by the preprocessor) becomes a RUNTIME uniform - the
        // picture's size is only known at Enhance time, never a parse-time constant
        for (const auto& sv : statics) {
            if (sv.init.empty()) continue;
            std::string init = sv.init;
            const bool symbolic = init.find("BUFFER_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_HEIGHT") != std::string::npos ||
                                  init.find("BUFFER_RCP_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_RCP_HEIGHT") != std::string::npos;
            const std::string type = FxTypeToGlsl(sv.type);
            // an ARRAY static: 'const float RayIncPreset[5] = {2, 1.14, ...};' - no ES
            // {..} initializer: the elements become individual consts (NGLighting's
            // quality presets - the body indexes them by a #define)
            if (sv.count != "0" && init.size() > 2 && init[0] == '{') {
                std::string body = init.substr(1, init.size() - 2);   // strip { }
                std::vector<std::string> elems;
                std::string cur;
                int d9 = 0;
                for (char c : body) {
                    if (c == '(') ++d9;
                    if (c == ')') --d9;
                    if (c == ',' && d9 == 0) { elems.push_back(cur); cur.clear(); continue; }
                    cur += c;
                }
                if (!cur.empty()) elems.push_back(cur);
                const std::string base = FxSafeName(sv.name);
                for (std::size_t e9 = 0; e9 < elems.size(); ++e9) {
                    std::string elem = elems[e9];
                    // (the element may be an int literal - a float array wants floats)
                    if (elem.find_first_not_of("0123456789. ") == std::string::npos &&
                        elem.find('.') == std::string::npos)
                        elem += ".0";
                    out += "const " + type + " " + base + "_" + std::to_string(e9) + " = " + elem + ";\n";
                }
                out += type + " " + base + "[" + sv.count + "];\n";
                for (std::size_t e9 = 0; e9 < elems.size() && e9 < (std::size_t)std::atoi(sv.count.c_str()); ++e9)
                    out += base + "[" + std::to_string(e9) + "] = " + base + "_" + std::to_string(e9) + ";\n";
                continue;
            }
            if (symbolic) {
                // the BUFFER_* names stay symbolic: the picture's size is only known at
                // Enhance time - a RUNTIME uniform, never a folded constant (the round-6
                // statics edit dropped this block and 'const float AspectRatio =
                // BUFFER_WIDTH * ...' reached the shader - every technique broke)
                out += "uniform " + type + " " + FxSafeName(sv.name) + ";\n";
                continue;
            }
            std::string::size_type at = init.find('(');
            if (FxIsType(sv.type) && at != std::string::npos && init.substr(0, at).find_first_not_of(" \t") == std::string::npos) {
                init = "(" + init.substr(at + 1);
                init = type + init;
            }
            out += "const " + type + " " + FxSafeName(sv.name) + " = " + RewriteInit(init) + ";\n";
        }
        out += "\n";
        // the functions in call order (helpers first): a fixed point over 'needed'
        std::vector<const FxFunction*> order;
        OrderedFunctions(ps, needed, &order);
        // the NAME->TYPE table: every uniform and static the file declares (the wraps
        //  key on it: a bool uniform must not wrap 'if(LinearConvert)' in fx_truthy -
        //  NGLighting's proof - and the scalar->vec assign must not touch 'p = pix' where
        //  pix is a vec2 static). FILLED BEFORE THE BODIES: the walks key on it during
        //  their own emission (the SSSR proof - the table was filled after the bodies
        //  ran and every wrap read a stale, empty one)
        global_types_.clear();
        for (const auto& u : uniforms) {
            const std::string t =
                u.components > 1 ? "vec" + std::to_string(u.components) :
                u.type == 'b' ? "bool" : u.type == 'i' ? "int" : "float";
            global_types_[u.name] = t;
            global_types_[FxFlat(u.name)] = t;
            // a namespaced uniform's BARE name too: the bodies inside the namespace read
            // it unprefixed ('UI_QUALITY_PRESET'), and the index wrap keys on the bare
            // read - the SSSR proof caught it missing under both the qualified and the
            // flattened keys
            {
                const std::size_t at = u.name.rfind("::");
                if (at != std::string::npos) global_types_[u.name.substr(at + 2)] = t;
            }
            // (2.1.2) the uniform's BARE emit name too (UIMask's fMask_Intensity inside
            //  the namespace: the decl is UIMask_fMask_Intensity, the use stays bare)
            if (u.name.rfind("::") != std::string::npos)
                sampler_glsl_[u.name.substr(u.name.rfind("::") + 2)] = FxSafeName(u.name);
        }
        for (const auto& sv : statics) global_types_[sv.name] = FxTypeToGlsl(sv.type);
        for (const FxFunction* f : order) EmitFunction(*f, out);
        // main: the pass's PS with the semantics wired. The vertex stage's v_uv must be
        // declared here (the fragment reads it; a TEXCOORD param without one reads 0.5)
        out += "\nin vec2 v_uv;\nvoid main() {\n";
        // the args: SV_Position -> gl_FragCoord; TEXCOORD* -> the v_uv; the out param -> the frag out
        // the PS's return type decides the wiring: a vec3 result becomes vec4(r, 1.0)
        const std::string rt = FxTypeToGlsl(ps.ret);
        const bool ret3 = (rt == "vec3");
        const bool ret_void = (rt == "void");
        // the call's ARGUMENTS first (the out params read their own locals) - then the
        // whole expression, the vec3 wrap OUTSIDE the call's own parens
        std::string args;
        bool first = true;
        std::string writes, decls;
        for (const auto& prm : ps.params) {
            if (!first) args += ", ";
            first = false;
            if (prm.out_) {
                decls += "    " + FxTypeToGlsl(prm.type) + " fx_out_" + prm.name + ";\n";
                args += "fx_out_" + prm.name;
                continue;
            }
            if (prm.semantic == "SV_Position") args += "gl_FragCoord";
            else if (prm.type == "float2") args += "v_uv";
            else if (prm.type == "float4") args += "vec4(v_uv, 0.0, 1.0)";
            else args += prm.name;
        }
        std::string call;
        if (ret_void) {
            call = "    " + FxFlat(ps.name) + "(" + args + ");\n";
        } else {
            call = "    vec4 fx_ret = " + std::string(ret3 ? "vec4(" : "") +
                   FxFlat(ps.name) + "(" + args + ")" + std::string(ret3 ? " , 1.0)" : "") + ";\n";
        }
        for (const auto& prm : ps.params)
            if (prm.out_ && (prm.semantic == "SV_Target" || prm.semantic.rfind("SV_Target", 0) == 0)) {
                const std::string pt = FxTypeToGlsl(prm.type);
                if (pt == "float")
                    writes += "    ReShade_FragColor = vec4(fx_out_" + prm.name + ", 0.0, 0.0, 1.0);\n";
                else if (pt == "vec2")
                    writes += "    ReShade_FragColor = vec4(fx_out_" + prm.name + ", 0.0, 1.0);\n";
                else if (pt == "vec3")
                    writes += "    ReShade_FragColor = vec4(fx_out_" + prm.name + ", 1.0);\n";
                else
                    writes += "    ReShade_FragColor = fx_out_" + prm.name + ";\n";
            }
        if (writes.empty() && !ret_void)
            writes = "    ReShade_FragColor = fx_ret;\n";
        out += decls;
        out += call;
        out += writes;
        out += "}\n";
        return out;
    }

private:
    const std::vector<ParserTok>& t_;
    const Parser& p_;
    std::map<std::size_t, std::size_t> marks_;   // token index -> out length before it
    bool floatify_ints_ = false;                 // (the % rewrite's mod spans)
    int bracket_depth_ = 0;                      // inside '[' ... ']': indices stay int
    bool int_decl_ctx_ = false;                 // after an 'int' decl: its init stays int
    bool int_array_ctx_ = false;               // an int array's {..} elements stay int
    struct LastDecl { std::string name, type, count; bool array = false;
                      std::size_t tok = 0; } last_decl_;
    std::string ret_type_;      // the emitted function's return type ('' = void)
    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules
    bool for_float_ = false;     // a float counter (a name bound: the uniform feeds)
    int for_depth_ = 0;
    std::map<std::string, std::string> scope_types_;   // name -> the GLSL type (local decls)
    std::map<std::string, std::string> global_types_;
    // (2.1.2) a namespaced sampler's BARE use -> its GLSL name (UIMask's tex2D(Backup,...))
    std::map<std::string, std::string> sampler_glsl_;  // uniforms + statics (the wraps' key)
    // the merged lookup: a local's type first, then a global's (the wraps' single key)
    const std::string* TypeOf(const std::string& n) const {
        auto it = scope_types_.find(n);
        if (it != scope_types_.end()) return &it->second;
        auto it2 = global_types_.find(n);
        if (it2 != global_types_.end()) return &it2->second;
        return nullptr;
    }
    bool pending_bool_wrap_ = false;   // the if/while group needs the fx_truthy wrap
    std::string pending_vec_wrap_;   // (2.1.2) 'cond ? vec : scalar': the false branch
                                      //  widens when its head id emits
    std::string pending_true_wrap_;  // ...and 'cond ? scalar : vec': the true branch's
    bool ternary_handled_ = false;     // (the '?' wrap's reentrancy guard)
    std::stack<bool> bool_wrap_open_;  // an open wrap: close at its ')'
    int bool_paren_depth_ = 0;         // the nested parens inside a wrap

    static std::string FxTypeToGlsl(const std::string& t) {
        if (t == "float" || t == "half") return "float";
        if (t == "float2") return "vec2";
        if (t == "float3") return "vec3";
        if (t == "float4") return "vec4";
        if (t == "int" || t == "uint") return "int";
        if (t == "int2") return "ivec2";
        if (t == "int3") return "ivec3";
        if (t == "int4") return "ivec4";
        if (t == "bool") return "bool";
        if (t == "bool2") return "bvec2";
        if (t == "bool3") return "bvec3";
        if (t == "bool4") return "bvec4";
        if (t == "float2x2") return "mat2";
        if (t == "float3x3") return "mat3";
        if (t == "float4x4") return "mat4";
        if (t == "sampler" || t == "sampler2D") return "sampler2D";
        return FxFlat(t);   // (a struct: its own name, flattened)
    }

    void OrderedFunctions(const FxFunction& root, const std::set<std::string>& needed,
                          std::vector<const FxFunction*>* order) {
        // the call graph: a function's calls = the Ids in its body that are function names.
        // Emit in a DFS post-order from the root (a helper before its caller), the
        // 'needed' set is every function the passes use (a shared helper reaches both).
        std::set<std::size_t> done;
        std::function<void(const FxFunction&)> visit = [&](const FxFunction& f) {
            // the OVERLOADS: a file may declare two functions of one name (NGLighting's
            //  UVtoPos x2) - the visit keys by the FUNCTION'S INDEX, not its name, so both
            //  signatures emit and GLSL's own overload resolution takes the call
            if (done.count(f.body0 * 131071 + f.params.size() * 7 + f.name.size())) return;
            done.insert(f.body0 * 131071 + f.params.size() * 7 + f.name.size());
            for (std::size_t i = f.body0; i < f.body1 && i < t_.size(); ++i) {
                if (t_[i].kind != ParserTok::Id) continue;
                const std::string& n = t_[i].text;
                if (!needed.count(n) && !p_.HasFunction(n)) continue;
                // (the OVERLOADS: every function of this name is visited - NGLighting's
                // UVtoPos x2 both emit, and GLSL's own rules pick the call's match)
                for (const auto& fn : p_.functions) {
                    if (fn.name != n) continue;
                    if (fn.body0 == f.body0 && fn.body1 == f.body1) {
                        // (a recursion: a prototype ahead - GLSL allows it)
                        protos_.push_back(f.name);
                        continue;
                    }
                    visit(fn);
                }
            }
            order->push_back(&f);
        };
        visit(root);
        // (the overload pairs: a call site reaches BOTH by name and the visit dedups by
        // the (name, param-count) key, so each signature emits once; a sweep of ALL
        // 'needed' names was WRONG - it emitted the dead ReShade-namespace helpers whose
        // bodies reference samplers the pass never declared, and every shader broke)
    }

    std::vector<std::string> protos_;

    // one function: the signature (semantics dropped, out kept) + the body rewritten
    void EmitFunction(const FxFunction& f, std::string& out) {
        std::string sig = (f.ret == "void" ? "void" : FxTypeToGlsl(f.ret)) + " " + FxSafeName(f.name) + "(";
        bool first = true;
        for (const auto& prm : f.params) {
            if (!first) sig += ", ";
            first = false;
            std::string q;
            if (prm.out_) q = "out ";
            sig += q + FxTypeToGlsl(prm.type) + " " + prm.name;
        }
        sig += ")";
        // a recursion's prototype (the emitted body follows later in the order)
        for (const auto& proto : protos_)
            if (proto == f.name && !out.empty() &&
                out.find(FxFlat(f.name) + "(") == std::string::npos) { /* declared below */ }
        scope_types_.clear();
        for (const auto& prm : f.params)
            if (prm.name.size()) scope_types_[prm.name] = FxTypeToGlsl(prm.type);
        out += sig + " {\n";
        ret_type_ = (f.ret == "void" ? "" : FxTypeToGlsl(f.ret));
        Nested(f.body0, f.body1, out);
        out += "}\n\n";
    }

    // the body: the systematic per-token rewrites
    // (the % rewrite re-walks spans with integral literals float-ified: GLSL's mod is
    //  float-only and the corpus's 'x % 289.0' carries bare '2's)
    void EmitTokensF(std::size_t from, std::size_t to, std::string& out) {
        const bool save = floatify_ints_;
        floatify_ints_ = true;
        EmitTokens(from, to, out);
        floatify_ints_ = save;
    }
    // the nested-span emission: the shared marks_ table SNAPSHOT and RESTORE - a nested
    // walk overwrote the outer walk's out-length checkpoints, and a later truncation (the
    // % rewrite, the vec compare, the ternary) then cut at a stale length and ate real
    // code ('Formula == 7' lost a paren in the Curves proof)
    void Nested(std::size_t from, std::size_t to, std::string& out) {
        const auto save_marks = marks_;
        const auto save_scope = scope_types_;
        const auto save_decl = last_decl_;
        const bool save_f = floatify_ints_;
        const int save_br = bracket_depth_;
        EmitTokens(from, to, out);
        marks_ = save_marks;
        scope_types_ = save_scope;
        last_decl_ = save_decl;
        floatify_ints_ = save_f;
        bracket_depth_ = save_br;
    }
    void EmitTokens(std::size_t from, std::size_t to, std::string& out) {
        bool need_space = false;
        std::string prev_word;
        for (std::size_t i = from; i < to && i < t_.size(); ++i) {
            const ParserTok& tok = t_[i];
            const std::string& w = tok.text;
            marks_[i] = out.size();   // (the % rewrite truncates back to a token's start)
            // the type words -> the GLSL type words (a ctor 'float2(' -> 'vec2(')
            if (tok.kind == ParserTok::Id) {
                std::string piece;
                // a namespace-qualified call: ReShade::GetLinearizedDepth
                std::string name = w;
                std::size_t j = i;
                if (j + 2 < to && t_[j + 1].text == "::") {
                    name += "::" + t_[j + 2].text;
                    j += 2;
                    while (j + 2 < to && t_[j + 1].text == "::") { name += "::" + t_[j + 2].text; j += 2; }
                }
                // (2.1.2) the ternary's pending branch widen: the id is a branch's head,
                //  the wrap was set at the '?' - emit vecN( branch ). The TRUE branch
                //  ends at the ':' (the pending_true_ one), the FALSE one at the ';'/','/')'.
                if (!pending_true_wrap_.empty() && name.find("::") == std::string::npos &&
                    TypeOf(name) != nullptr && *TypeOf(name) == "float") {
                    const std::string vt = pending_true_wrap_;
                    pending_true_wrap_.clear();
                    std::size_t e7 = i + 1;
                    int d7 = 0;
                    while (e7 < to) {
                        const std::string& x7 = t_[e7].text;
                        if (x7 == "(" || x7 == "[") ++d7;
                        else if (x7 == ")" || x7 == "]") { if (d7 == 0) break; --d7; }
                        else if (d7 == 0 && (x7 == ":" || x7 == ";")) break;
                        ++e7;
                    }
                    if (e7 > i) {
                        if (need_space) out += " ";
                        out += vt + "(";
                        Nested(i, e7, out);
                        out += ")";
                        i = e7 - 1;   // (the ':' or ';' itself emits after)
                        need_space = false;
                        prev_word = ")";
                        continue;
                    }
                }
                if (!pending_vec_wrap_.empty() && name.find("::") == std::string::npos &&
                    TypeOf(name) != nullptr && *TypeOf(name) == "float") {
                    const std::string vt = pending_vec_wrap_;
                    pending_vec_wrap_.clear();
                    // the branch's end: the next ';' or ')' or ',' at depth 0
                    std::size_t e7 = j + 1;
                    int d7 = 0;
                    while (e7 < to) {
                        const std::string& x7 = t_[e7].text;
                        if (x7 == "(" || x7 == "[") ++d7;
                        else if (x7 == ")" || x7 == "]") { if (d7 == 0) break; --d7; }
                        else if (d7 == 0 && (x7 == ";" || x7 == ",")) break;
                        ++e7;
                    }
                    if (e7 > j) {
                        if (need_space) out += " ";
                        out += vt + "(";
                        Nested(j, e7, out);
                        out += ")";
                        i = e7 - 1;
                        need_space = false;
                        prev_word = ")";
                        continue;
                    }
                }
                // (2.1.2) a namespaced SAMPLER's bare use: the id is the sampler's
                // plain name and the map holds its GLSL spelling (UIMask's Backup)
                if (name.find("::") == std::string::npos && sampler_glsl_.count(name) &&
                    !FxIsType(name) && !p_.HasFunction(name) &&
                    scope_types_.find(name) == scope_types_.end()) {
                    if (need_space) out += " ";
                    out += sampler_glsl_[name];
                    need_space = true;
                    i = j;
                    continue;
                }
                // a BOOL-TYPED name in a NUMERIC operand slot: 'min(1.0 - outbound.r,
                // mask)' and 'HistoryLength *= mask' - HLSL bools auto-convert to float;
                // GLSL needs float(name). Fires when the prev token is an operator/comma
                // and the next is ')' ';' or another operator (a bool CONTEXT like
                // 'if(mask)' or 'mask &&' does not match this shape).
                {
                    const std::string name = w;   // (the Id branch's own 'name' is scoped there)
                    if (name.size() && !FxIsType(name) && !p_.HasFunction(name) &&
                        bool_wrap_open_.empty() && !pending_bool_wrap_ && !in_for_head_) {
                    const std::string* bt2 = TypeOf(name);
                    if (bt2 != nullptr && *bt2 == "bool" &&
                        i > from && i + 1 < to) {
                        const std::string& pv = t_[i - 1].text;
                        const std::string& nx = t_[i + 1].text;
                        // (NO '(' here: 'if(boolname)' is a CONDITION, not a numeric
                        //  slot - the Deband proof wrapped enable_weber and the if
                        //  broke. The if-conditions pass through fx_truthy instead.)
                        static const std::set<std::string> kNumOps = {
                            "+", "-", "*", "/", "%", ",", "*=", "+=", "-=", "/="};
                        bool prev_op = kNumOps.count(pv) > 0;
                        // a MATH '(' opens a numeric slot too ('wsum += (mask * w)') -
                        // but an if/while condition's '(' does NOT: check the word before
                        // the paren ('if'/'while'/'for' -> a condition; else arithmetic)
                        if (!prev_op && pv == "(" && i >= 2) {
                            const std::string& gp = t_[i - 2].text;
                            if (gp != "if" && gp != "while" && gp != "for" && gp != "!")
                                prev_op = true;
                        }
                        const bool next_end = nx == ")" || nx == ";" || nx == "," ||
                                              kNumOps.count(nx) > 0;
                        if (prev_op && next_end) {
                            if (need_space) out += " ";
                            out += "float(" + FxFlat(name) + ")";
                            need_space = true;
                            prev_word = ")";
                            continue;
                        }
                    }
                    }
                }

                // the INT-PARAM ARG of a file-function call: 'AdaptiveBox(0, ...)'
                // with 'in int size' - the bare Num was floatified and no overload
                // matched (the Tonemap proof). The lone Num arg wraps int(...) per the
                // callee's param table.
                if (j + 1 < to && t_[j + 1].text == "(" && name.find("::") == std::string::npos) {
                    const FxFunction* fn6 = nullptr;
                    for (const auto& f6 : p_.functions)
                        if (f6.name == name && !f6.params.empty()) { fn6 = &f6; break; }
                    if (fn6 != nullptr) {
                        // walk the args, tracking the top-level commas
                        std::size_t a6 = j + 2;
                        int d6 = 1;
                        int argn = 0;
                        while (a6 < to) {
                            const std::string& x6 = t_[a6].text;
                            if (x6 == "(") ++d6;
                            else if (x6 == ")") { --d6; if (d6 == 0) break; }
                            else if (d6 == 1 && x6 == ",") ++argn;
                            ++a6;
                        }
                        (void)argn;
                        // single-pass: only the FIRST arg as a lone Num with an int param
                        if (fn6->params[0].type == "int" && j + 4 < to &&
                            t_[j + 2].kind == ParserTok::Num && t_[j + 3].text == ",") {
                            std::string n6 = t_[j + 2].text;
                            if (n6.find_first_not_of("0123456789") == std::string::npos) {
                                if (need_space) out += " ";
                                out += name + "(int(" + n6 + ")";
                                i = j + 2;   // (the for's ++i -> the ',')
                                need_space = false;
                                prev_word = ")";
                                continue;
                            }
                        }
                    }
                }
                // the ONE-ARG CALL to a file function whose param is a VECTOR, the
                // arg scalar: 'Tonemapper(lum(color.rgb))' - HLSL widens the float arg
                // to the float3 param; GLSL needs vec3(...). The .x read after it then
                // stays legal too (a vec3 result). (the Tonemap proof)
                if (j + 1 < to && t_[j + 1].text == "(" && name.find("::") == std::string::npos) {
                    const FxFunction* fn5 = nullptr;
                    bool has_scalar_overload = false;
                    for (const auto& f5 : p_.functions) {
                        if (f5.name != name) continue;
                        // (an OVERLOAD SET: 'float InvTonemapper(float)' beside the
                        //  float3 one - the scalar arg belongs to the SCALAR overload
                        //  and must not widen - the SSSR proof caught
                        //  'InvTonemapper((GI)?1:Roughness)' widened to vec3)
                        if (f5.params.size() == 1 && !f5.params[0].array &&
                            (f5.params[0].type == "float" || f5.params[0].type == "int" ||
                             f5.params[0].type == "uint" || f5.params[0].type == "bool"))
                            has_scalar_overload = true;
                        if (fn5 == nullptr && f5.params.size() == 1) fn5 = &f5;
                    }
                    if (!has_scalar_overload && fn5 != nullptr && fn5->params.size() == 1 &&
                        !fn5->params[0].array && !fn5->params[0].out_ &&
                        (fn5->params[0].type == "float2" || fn5->params[0].type == "float3" ||
                         fn5->params[0].type == "float4")) {
                        std::size_t a5 = j + 2;
                        int d5 = 1;
                        bool comma5 = false;
                        while (a5 < to) {
                            const std::string& x5 = t_[a5].text;
                            if (x5 == "(") ++d5;
                            else if (x5 == ")") { --d5; if (d5 == 0) break; }
                            else if (d5 == 1 && x5 == ",") { comma5 = true; break; }
                            ++a5;
                        }
                        bool all_s5 = !comma5 && a5 > j + 2;
                        for (std::size_t q5 = j + 2; q5 < a5 && all_s5; ++q5) {
                            const ParserTok& t5 = t_[q5];
                            if (t5.kind == ParserTok::Id) {
                                if (FxIsType(t5.text) && t5.text != "float" && t5.text != "int" &&
                                    t5.text != "uint" && t5.text != "bool") all_s5 = false;
                                else if (t5.text == "texture" || t5.text == "textureLod" ||
                                         t5.text == "tex2D" || t5.text == "tex2Dlod") all_s5 = false;
                                else if (q5 + 1 < a5 && t_[q5 + 1].text == "(") {
                                    // a CALL: skip its WHOLE group - the type is the
                                    // return, and the vec-typed ARGS inside ('color' in
                                    // 'lum(color.rgb)') say nothing about the result
                                    int dd6 = 0;
                                    std::size_t e6 = q5 + 1;
                                    while (e6 < a5) {
                                        if (t_[e6].text == "(") ++dd6;
                                        else if (t_[e6].text == ")") { --dd6; if (dd6 == 0) break; }
                                        ++e6;
                                    }
                                    q5 = e6;
                                } else {
                                    const std::string* st5 = TypeOf(t5.text);
                                    const bool swz5 = q5 + 2 < a5 && t_[q5 + 1].text == "." &&
                                        t_[q5 + 2].text.size() == 1;
                                    if (st5 && st5->rfind("vec", 0) == 0 && !swz5) all_s5 = false;
                                }
                            }
                            if (t5.text == "." && q5 + 1 < a5 && t_[q5 + 1].text.size() > 1 &&
                                t_[q5 + 1].text.find_first_not_of("xyzwrgba") == std::string::npos)
                                all_s5 = false;
                        }
                        if (all_s5) {
                            const std::string vt5 = FxTypeToGlsl(fn5->params[0].type);
                            if (need_space) out += " ";
                            out += name + "(" + vt5 + "(";
                            Nested(j + 2, a5, out);
                            out += "))";
                            i = a5;
                            need_space = false;
                            prev_word = ")";
                            continue;
                        }
                    }
                }
                // (the step/min/max/clamp scalar-second widen is WITHDRAWN: it widened scalar calls too
//  - NGLighting's 'max(T, 0.0001)' became 'max(float, vec3)'. The corpus's true
//  scalar-second vec forms are Curves' alone; the helpers carry what GLSL accepts raw.)

// the BUFFER_* symbols -> the runtime uniforms (the picture's own size).
                // an ARRAY INDEX in brackets: a float-typed name used as an index -
                // 'RaySteps[UI_QUALITY_PRESET]' with the int-uniforms-as-floats rule -
                // GLSL wants int(...) there and only there (the SSSR proof)
                if (bracket_depth_ > 0 && name.size() && !FxIsType(name) &&
                !p_.HasFunction(name)) {
                const std::string* it3 = TypeOf(name);
                // the WHOLE bracket content is this one name: '[' name ']'
                const bool lone = i + 1 < to && t_[i + 1].text == "]" &&
                i > from && t_[i - 1].text == "[";
                if (it3 != nullptr && (*it3 == "float" || *it3 == "int") && lone) {
                if (need_space) out += " ";
                out += "int(" + FxFlat(name) + ")";
                need_space = true;
                prev_word = ")";
                continue;
                }
                }
                // THE WHOLE ID CHAIN IS ONE if/else-if: the LumeSharpen proof caught the
                // final 'else' clobbering a rewrite set above it.
                if (name == "BUFFER_WIDTH") piece = "__fx_pic_size.x";
                else if (name == "BUFFER_HEIGHT") piece = "__fx_pic_size.y";
                else if (name == "BUFFER_RCP_WIDTH") piece = "__fx_pic_texel.x";
                else if (name == "BUFFER_RCP_HEIGHT") piece = "__fx_pic_texel.y";
                else if (name == "ReShade::BackBuffer") { piece = "ReShade_BackBuffer"; i = j; }
                else if (name == "ReShade::GetLinearizedDepth") { piece = "__fx_ldepth"; i = j; }
                else if (name == "ReShade::GetCursorPosition") { piece = "__fx_cursor"; i = j; }
                else if (name == "rsqrt") { piece = "inversesqrt"; }
                else if (name == "ddx" || name == "ddy" || name == "frac" || name == "saturate" ||
                         name == "lerp" || name == "rcp" || name == "mad" || name == "mul") {
                    // (the helper functions in the preamble carry these names AS IS - the
                    //  preamble defines saturate/lerp/rcp/mad/mul so the body reads work)
                    piece = name;
                }
                else if (name == "tex2Dlod") {
                    // tex2Dlod(s, float4(uv.x, uv.y, z, w)): the HLSL form - the 3rd
                    // component of the coord vec4 is the LOD. Emitted as
                    // textureLod(s, vec2(c.x, c.y), c.z or the 4th arg).
                    // (the corpus's form: float4(uv, 0.0, 0.0) - the LOD is arg 3)
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        // find the float4 ctor's span: '(' s ',' float4 '(' a ',' b ',' lod ...
                        std::size_t k2 = i + 1;   // the '('
                        int d2 = 0;
                        std::size_t c4 = 0;
                        // walk to the float4 token at depth 1
                        std::size_t q2 = k2 + 1;
                        int dd = 1;
                        while (q2 < to) {
                            const std::string& x2 = t_[q2].text;
                            if (x2 == "(") ++dd;
                            else if (x2 == ")") { --dd; if (dd == 0) break; }
                            else if (dd == 1 && x2 == ",") { c4 = q2; break; }
                            ++q2;
                        }
                        // the sampler span [k2+1, c4)
                        // the coord: a float4 ctor at c4+1
                        if (c4 > 0 && c4 + 1 < to && FxIsType(t_[c4 + 1].text)) {
                            const std::string c4t = t_[c4 + 1].text;
                            // the ctor's args: '(' a ',' b ',' c [',' d] ')'
                            std::size_t a0 = c4 + 2;
                            if (a0 < to && t_[a0].text == "(") ++a0;
                            std::size_t p2 = a0;
                            int depth3 = 1;
                            std::vector<std::size_t> commas3;
                            while (p2 < to) {
                                const std::string& x3 = t_[p2].text;
                                if (x3 == "(") ++depth3;
                                else if (x3 == ")") { --depth3; if (depth3 == 0) break; }
                                else if (depth3 == 1 && x3 == ",") commas3.push_back(p2);
                                ++p2;
                            }
                            // (d2 unused; silence)
                            (void)d2; (void)k2;
                            const std::size_t end3 = p2;   // the ctor's ')'
                            if (commas3.size() >= 2) {
                                // float4(uv, 0.0, 0.0) - a VEC uv then two scalars (the
                                // corpus's form) OR float4(uv.x, uv.y, lod, _) - four
                                // scalars. Rule: 2 commas (3 args): uv = arg1, lod = arg3;
                                // 3 commas (4 args): uv = vec2(arg1, arg2), lod = arg3.
                                if (need_space) out += " ";
                                out += "textureLod(";
                                Nested(k2 + 1, c4, out);   // the sampler
                                out += ", ";
                                if (commas3.size() >= 3) {
                                    out += "vec2(";
                                    Nested(a0, commas3[0], out);
                                    out += ", ";
                                    Nested(commas3[0] + 1, commas3[1], out);
                                    out += ")";
                                } else {
                                    Nested(a0, commas3[0], out);   // the one-arg uv
                                }
                                out += ", ";
                                EmitTokensF(commas3.back() + 1, end3, out);   // the LOD (a float, '0' -> '0.0')
                                out += ")";
                                // the rest of the call's ')'
                                // find the call's closing paren: after the ctor's ')'
                                std::size_t endc = end3 + 1;
                                if (endc < to && t_[endc].text == ")") { i = endc; need_space = false; prev_word = "textureLod"; continue; }
                            }
                        }
                    }
                    piece = "textureLod";   // (the fallback: a plain 3-arg call)
                }
                else if (name == "any" || name == "all") {
                    // the vec compare inside: 'any(color > saturate(color))' - GLSL's
                    // any() takes a bvec; the compare becomes greaterThan/lessThan
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        std::size_t k2 = i + 1;
                        int d2 = 0;
                        std::size_t cmp = 0;
                        std::string cop;
                        while (k2 < to) {
                            const std::string& x2 = t_[k2].text;
                            if (x2 == "(") ++d2;
                            else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                            else if (d2 == 1 && (x2 == ">" || x2 == "<" || x2 == "<=" || x2 == ">=")) {
                                cmp = k2; cop = x2; break;
                            }
                            ++k2;
                        }
                        if (cmp > 0) {
                            // the compare found at depth 1 - the scan CONTINUES to the
                            // group's close so the RHS span is whole (the first break left
                            // k2 AT the compare and the RHS emitted empty: 'any(greaterThan(
                            // color, )))' in the Levels proof)
                            while (k2 < to) {
                                const std::string& x2 = t_[k2].text;
                                if (x2 == "(") ++d2;
                                else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                                ++k2;
                            }
                            const std::string gop = (cop == ">" || cop == ">=") ?
                                (cop == ">" ? "greaterThan" : "greaterThanEqual") :
                                (cop == "<" ? "lessThan" : "lessThanEqual");
                            if (need_space) out += " ";
                            out += name + "(" + gop + "(";
                            Nested(i + 2, cmp, out);
                            out += ", ";
                            Nested(cmp + 1, k2 - 1, out);
                            out += "))";
                            i = k2 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                    piece = name;
                }
                else if (name == "dot" || name == "pow" || name == "cross" ||
                         name == "min" || name == "max" || name == "step" ||
                         name == "distance" || name == "mod") {
                    // the SCALAR-FIRST mixes: HLSL broadcasts ('dot(0.333, vec3)' in
                    // NGLighting). The first arg a bare number and the second not -> the
                    // wrap vec3(num). pow(2, X) the same (Deband's bit depth).
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        std::size_t k2 = i + 1;
                        int d2 = 0;
                        std::vector<std::size_t> commas;
                        while (k2 < to) {
                            const std::string& x2 = t_[k2].text;
                            if (x2 == "(") ++d2;
                            else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                            else if (d2 == 1 && x2 == ",") commas.push_back(k2);
                            ++k2;
                        }
                        // the FIRST arg a bare Num and the second arg PROVEN a vector:
                        // a swizzle, a texture read, a scope-typed vec name, or a vec
                        // ctor inside. (the dot/pow/max/min scalar pairs STAY scalar:
                        // 'max(0.000025, saturate(radius))' widened to 'max(vec3,
                        // float)' and a float function returned a vec3 - the
                        // NGLighting proof)
                        bool rhs_vec = false;
                        if (!commas.empty()) {
                            // (q2 < k2-1: the span INCLUDES the last token before ')'
                            //  - the old 'q2+1 < k2-1' skipped it and max(0, result) with
                            //  a vec4 result stayed scalar - the Catrom proof)
                            for (std::size_t q2 = commas[0] + 1; q2 < k2 - 1; ++q2) {
                                const ParserTok& t2 = t_[q2];
                                if (t2.kind == ParserTok::Id) {
                                    if (t2.text == "texture" || t2.text == "textureLod" ||
                                        t2.text == "tex2D" || t2.text == "tex2Dlod" ||
                                        t2.text == "tex2Doffset" || t2.text == "tex2Dsize" ||
                                        t2.text == "textureOffset" || t2.text == "__fx_ldepth") {
                                        // a single-letter swizzle after the call reads
                                        // SCALAR: 'texture(...).r' (the SSSR 'max(1,
                                        // tex2D(..).r)' widened to a vec3 and a float
                                        // local went vec)
                                        if (q2 + 3 < k2 - 1 && t_[q2 + 1].text == "(") {
                                            // walk to the call's ')' then check '.'+letter
                                            int dd2 = 0;
                                            std::size_t e2 = q2 + 1;
                                            while (e2 < k2 - 1) {
                                                if (t_[e2].text == "(") ++dd2;
                                                else if (t_[e2].text == ")") { --dd2; if (dd2 == 0) break; }
                                                ++e2;
                                            }
                                            const bool sw = e2 + 3 < to &&
                                                t_[e2 + 1].text == "." &&
                                                t_[e2 + 2].text.size() == 1;
                                            rhs_vec = !sw;
                                            break;
                                        }
                                        rhs_vec = true; break;
                                    }
                                    if (t2.text.size() > 3 && (t2.text[0] == 'v') &&
                                        FxIsType(t2.text)) { rhs_vec = true; break; }
                                    auto it2 = scope_types_.find(t2.text);
                                    if (it2 != scope_types_.end() && it2->second.size() == 4 &&
                                        it2->second[0] == 'v') { rhs_vec = true; break; }
                                }
                                if (t2.text == "." && q2 + 1 < k2 - 1) {
                                    const std::string& sw = t_[q2 + 1].text;
                                    if (sw.size() >= 2 && sw != "x" && sw != "y" &&
                                        sw != "z" && sw != "w" && sw != "r" && sw != "g" &&
                                        sw != "b" && sw != "a") { rhs_vec = true; break; }
                                }
                            }
                        }
                        // the wrap TYPE: the RHS's own vecN (a scope-typed Id) - the
                        // hardcoded vec3 made max(vec3(0), result) with a vec4 result
                        // (the Catrom proof). Falls back vec3 when the RHS's type is
                        // only proven by shape (a swizzle/ctor), not a name.
                        std::string rhs_vt = "vec3";
                        if (!commas.empty() && t_[commas[0] + 1].kind == ParserTok::Id) {
                            const std::string* rt2 = TypeOf(t_[commas[0] + 1].text);
                            if (rt2 != nullptr && rt2->rfind("vec", 0) == 0) rhs_vt = *rt2;
                        }
                        if (!commas.empty() && rhs_vec &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] >= i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {
                            if (need_space) out += " ";
                            out += name + "(" + rhs_vt + "(";
                            std::string num3 = t_[i + 2].text;
                            while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                num3.pop_back();
                            out += num3 + ")";
                            Nested(i + 3, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;
                        }
                        // the SECOND arg a bare Num OR a scalar Id (a static const
                        // float) and the first a scope-typed vec: 'pow(color, sRGBGamma)'
                        // -> pow(color, vec3(sRGBGamma)) - HLSL broadcasts the scalar
                        // exponent; GLSL rejects the vec/float mix (the NGLighting proof)
                        // the second-arg widen: the FIRST arg is typed vec (however
                        // many tokens it spans - 'ref[j] - ori' was missed and pow(vec3,
                        // 2.0) reached the driver: the Deband proof), the second a scalar
                        const bool second_scalar_num = !commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Num;
                        const bool second_scalar_id = !commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Id &&
                            (commas[0] + 2 > k2 - 1 || t_[commas[0] + 2].text == ")");
                        const std::string* vty7 = (second_scalar_num || second_scalar_id) &&
                            t_[i + 2].kind == ParserTok::Id ? TypeOf(t_[i + 2].text) : nullptr;
                        // (a call-shaped first arg types by the callee's return - the
                        //  'saturate(radius)' case; leave to the TypeOf table for now)
                        if (vty7 != nullptr && vty7->size() == 4 && (*vty7)[0] == 'v') {
                            const std::string vt = *vty7;
                            if (need_space) out += " ";
                            out += name + "(";
                            Nested(i + 2, commas[0], out);   // the first arg WHOLE ('ref[j] - ori' lost its span)
                            out += ", " + vt + "(";
                            if (second_scalar_num) {
                                std::string num3 = t_[commas[0] + 1].text;
                                while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                    num3.pop_back();
                                if (num3.find_first_not_of("0123456789") == std::string::npos)
                                    num3 += ".0";   // (pow's exponent is a float)
                                out += num3 + ")";
                            } else {
                                // the scalar Id: emitted whole (a static const name)
                                Nested(commas[0] + 1, commas[0] + 2, out);
                                out += ")";
                            }
                            Nested(commas[0] + 2, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;
                        }
                    }
                    piece = name;
                }
                else if (name == "sincos") {
                    // sincos(a, out s, out c) -> 's = sin(a); c = cos(a);' (HLSL's two-out
                    // intrinsic; GLSL has none - the Deband proof)
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        // the three args at depth 1
                        std::size_t k2 = i + 1;
                        int d2 = 0;
                        std::vector<std::size_t> commas;
                        while (k2 < to) {
                            const std::string& x2 = t_[k2].text;
                            if (x2 == "(") ++d2;
                            else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                            else if (d2 == 1 && x2 == ",") commas.push_back(k2);
                            ++k2;
                        }
                        if (commas.size() == 2) {
                            const std::size_t a0 = i + 2, y0 = commas[0] + 1, x0 = commas[1] + 1;
                            Nested(y0, commas[1], out);
                            out += " = sin(";
                            Nested(a0, commas[0], out);
                            out += "); ";
                            Nested(x0, k2 - 1, out);
                            out += " = cos(";
                            Nested(a0, commas[0], out);
                            out += ");";
                            i = k2 - 1;   // the call's ')'
                            need_space = false;
                            continue;
                        }
                    }
                    piece = "sincos";   // (the fallback)
                }
                else if (name == "tex2D" || name == "tex2Doffset" ||
                         name == "tex2Dfetch" || name == "tex2Dsize" || name == "tex2Dgrad" ||
                         name == "tex2Dgather" || name == "tex2Dms" || name == "tex2Dgatheroffset" ||
                         name == "tex2Dgatheroffsetblack") {
                    // (the HLSL texture intrinsics -> the GLSL ones; the names by form)
                    if (name == "tex2D" || name == "tex2Dms") piece = "texture";
                    else if (name == "tex2Doffset") piece = "textureOffset";
                    else if (name == "tex2Dfetch") piece = "texelFetch";
                    else if (name == "tex2Dsize") piece = "textureSize";
                    else if (name == "tex2Dgrad") piece = "textureGrad";
                    else if (name == "tex2Dgather" || name == "tex2Dgatheroffset" ||
                             name == "tex2Dgatheroffsetblack") piece = "textureGatherOffset";
                    i = j;
                }
                else if (FxIsType(name)) {
                    piece = FxTypeToGlsl(name);
                // an ivecN LOCAL used only in float math (NGLighting's BlueNoise
                    // 'int2 F' fed 'mod(frame, 8.0)' then 'texcoord += F'): HLSL converts,
                    // GLSL rejects every mix. If the declared name is never an array
                    // index ('[' right after it) in the rest of the body, emit the float
                    // vector - every float use then just works.
                    if (piece.rfind("ivec", 0) == 0 && i + 1 < to &&
                        t_[i + 1].kind == ParserTok::Id && from > 0) {
                        const std::string& lname = t_[i + 1].text;
                        bool indexed = false;
                        for (std::size_t q4 = i + 1; q4 + 1 < to; ++q4)
                            if (t_[q4].kind == ParserTok::Id && t_[q4].text == lname &&
                                t_[q4 + 1].text == "[") { indexed = true; break; }
                        if (!indexed) piece = "vec" + piece.substr(4);
                    }
                    if (in_for_head_ && for_float_ && name == "int") piece = "float";
                    i = j;
                    // a ctor: NO space between the TYPE and '(' (2.0.0's death - 'float
                    // (k)') - but the space BEFORE the type belongs: 'return vec3(' must
                    // not glue to 'returnvec3(' (the Curves proof caught it)
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        if (need_space) out += " ";
                        out += piece;
                        need_space = false;
                        prev_word = piece;
                        continue;
                    }
                } else if (p_.HasFunction(name)) {
                    piece = FxSafeName(name);   // (a use of a function: the reserved rename too)
                    i = j;
                } else {
                    piece = FxSafeName(name);   // (a plain name: 'output' -> 'output_')
                    i = j;
                }
                if (piece == "int") int_decl_ctx_ = true;
                if (name == "return" && !ret_type_.empty() && ret_type_[0] == 'v' &&
                    ret_type_.size() == 4) {
                    // the scalar RETURN in a vec function (NGLighting's roughness helpers)
                    std::size_t r1 = i + 1;
                    int d5 = 0;
                    while (r1 < to) {
                        const std::string& x5 = t_[r1].text;
                        if (x5 == "(") ++d5;
                        else if (x5 == ")") { if (d5 == 0) break; --d5; }
                        else if (d5 == 0 && x5 == ";") break;
                        ++r1;
                    }
                    bool all_scalar = r1 > i + 1;
                    for (std::size_t q5 = i + 1; q5 < r1; ++q5) {
                        const ParserTok& t5 = t_[q5];
                        if (t5.kind == ParserTok::Id) {
                            if (FxIsType(t5.text) && t5.text != "float" && t5.text != "int" &&
                                t5.text != "uint" && t5.text != "bool") { all_scalar = false; break; }
                            if (t5.text == "texture" || t5.text == "textureLod" ||
                                t5.text == "__fx_ldepth") { all_scalar = false; break; }
                            const std::string* st5c = TypeOf(t5.text);
                            const bool swizz5c = q5 + 2 < r1 && t_[q5 + 1].text == "." &&
                                t_[q5 + 2].text.size() == 1;
                            if (st5c && st5c->size() == 4 && (*st5c)[0] == 'v' && !swizz5c)
                                { all_scalar = false; break; }
                        }
                    }
                    if (all_scalar) {
                        out += "return " + ret_type_ + "(";
                        Nested(i + 1, r1, out);
                        out += ");";
                        i = r1;   // the ';'
                        need_space = false;
                        continue;
                    }
                }
                // the BOOL CONTEXT: 'if(x)' 'while(x)' with a non-bool x (HLSL's
                // nonzero-is-true; 'if(!GI)' 'if(mod(Frame, 2))' in the corpus). The wrap
                // fx_truthy(...) - inserted when the group's content is not a compare.
                // '!' is left alone (it needs a real bool: '!fx_truthy(x)' - handled by
                // the same wrap since '!' precedes the name).
                if ((name == "if" || name == "while") && i + 1 < to && t_[i + 1].text == "(") {
                    // scan the group: if it contains a compare op at depth 1, leave it
                    std::size_t k2 = i + 2;
                    int d2 = 1;
                    bool has_cmp = false, has_amp = false, has_bool_id = false;
                    while (k2 < to) {
                        const std::string& x2 = t_[k2].text;
                        if (x2 == "(") ++d2;
                        else if (x2 == ")") { --d2; if (d2 == 0) break; }
                        else if (d2 == 1 && (x2 == "==" || x2 == "!=" || x2 == "<" ||
                                 x2 == ">" || x2 == "<=" || x2 == ">=")) has_cmp = true;
                        else if (d2 == 1 && (x2 == "&&" || x2 == "||")) has_amp = true;
                        else if (d2 == 1 && t_[k2].kind == ParserTok::Id) {
                            const std::string* ty2 = TypeOf(x2);
                            if (ty2 && *ty2 == "bool") has_bool_id = true;
                        }
                        ++k2;
                    }
                    // (a lone BOOL name needs no wrap - 'if(LinearConvert)' with a bool
                    //  uniform wrapped to 'fx_truthy(1.0)' when the parse lost the name)
                    if (!has_cmp && !has_amp && !has_bool_id) pending_bool_wrap_ = true;
                }
                if (name == "for" && i + 1 < to && t_[i + 1].text == "(") {
                    // the for-head: 'int i = 1; i <= iterations;' - the counter's type
                    // depends on the BOUND: a name (a float uniform) -> a float counter
                    // ('i * p.x' inside the body works); a number ('j < 4') -> int (the
                    // body indexes with it) and the head's numbers stay int
                    std::size_t k2 = i + 2;
                    int d2 = 1;
                    std::string bound;
                    while (k2 < to) {
                        const std::string& x2 = t_[k2].text;
                        if (x2 == "(") ++d2;
                        else if (x2 == ")") { --d2; if (d2 == 0) break; }
                        else if (x2 == ";" && d2 == 1) { bound.clear(); ++k2; continue; }
                        if (bound == "=") {}
                        bound += x2;
                        ++k2;
                    }
                    // the bound: the token after the COMPARE OPERATOR in the condition
                    // ('i <= iterations' -> 'iterations', a name -> float counter; 'j < 4'
                    // -> '4', a number -> int counter and the head's numbers stay int)
                    std::string bound_tok;
                    int semis = 0;
                    bool after_cmp = false;
                    for (std::size_t q2 = i + 2; q2 < k2; ++q2) {
                        const std::string& x2 = t_[q2].text;
                        if (x2 == ";") { ++semis; after_cmp = false; continue; }
                        if (semis != 1) continue;
                        if (x2 == "<" || x2 == "<=" || x2 == ">" || x2 == ">=") { after_cmp = true; continue; }
                        if (after_cmp && (t_[q2].kind == ParserTok::Id || t_[q2].kind == ParserTok::Num)) {
                            bound_tok = x2;
                            break;
                        }
                    }
                    // the counter's TYPE: int ONLY when the loop's BODY indexes with it
                    //  ('offset[i]', 'ref[j]'); the float-math loops ('i * p.x') go float
                    //  so the int/float mixes vanish (the bound alone decided before: the
                    //  SNSamples loop folds to 'i <= 1' and still needs a float counter)
                    std::string counter_name;
                    for (std::size_t q2 = i + 2; q2 < k2; ++q2) {
                        if (t_[q2].kind == ParserTok::Id && (t_[q2].text == "int" ||
                            t_[q2].text == "uint")) {
                            if (q2 + 1 < k2 && t_[q2 + 1].kind == ParserTok::Id)
                                counter_name = t_[q2 + 1].text;
                            break;
                        }
                    }
                    bool indexes_body = false;
                    if (!counter_name.empty()) {
                        // the body: the '{' after the head, to its match
                        std::size_t b6 = k2;
                        while (b6 < to && t_[b6].text != "{") ++b6;
                        int d6 = 0;
                        std::size_t e6 = b6;
                        while (e6 < to) {
                            const std::string& x6 = t_[e6].text;
                            if (x6 == "{") ++d6;
                            else if (x6 == "}") { --d6; if (d6 == 0) { ++e6; break; } }
                            ++e6;
                        }
                        for (std::size_t q6 = b6 + 1; q6 + 1 < e6 && q6 + 2 < to; ++q6)
                            if (t_[q6].text == "[" && t_[q6 + 1].text == counter_name &&
                                t_[q6 + 2].text == "]") { indexes_body = true; break; }
                    }
                    for_float_ = !indexes_body;
                    for_depth_ = 0;   // (the '(' count within the head)
                    in_for_head_ = true;
                }
                // (a local decl shape: a TYPE word followed by a NAME - the '{' init
                //  rewrite and the swizzle rules need to know the name)
                if (FxIsType(name) &&
                    i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                    (i + 2 >= to || t_[i + 2].text == ";" || t_[i + 2].text == "=" ||
                     t_[i + 2].text == "[" || t_[i + 2].text == "," || t_[i + 2].text == ")")) {
                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                    last_decl_.count = "0";
                    // the mark key for the '{' trunc: the DECL'S FIRST TOKEN - the
                    // 'const'/'static' qualifier printed before the type must go with the
                    // truncation ('const float X[5]' keyed at 'float' left 'constfloat')
                    last_decl_.tok = i;
                    if (i > from && (t_[i - 1].text == "const" || t_[i - 1].text == "static"))
                        last_decl_.tok = i - 1;
                    // the scope's type table (the scalar->vec assign rule and the bvec
                    // && rule read it; 'bvec' starts with 'b' - the Deband proof caught
                    // banding_map missing from the table and the && rewrite never firing)
                    if (piece[0] == 'v' || piece[0] == 'b' || piece == "float" || piece == "int")
                        scope_types_[t_[i + 1].text] = piece;
                    // the DECL CONTINUATION: 'vec4 Min = 1e+7, Max = 0;' - the names after
                    // the commas share the type (NGLighting's AdaptiveBox proof)
                    {
                        std::size_t c9 = i + 2;   // at the decl's own '='
                        while (c9 + 3 < to) {
                            // from the '=' scan to the ',' at depth 0; then Id Id.
                            // (the balanced parens SKIPPED: 'Min = vec4(1e+7), Max =
                            // 0;' stopped at the ctor's ')' - and the walk STARTED one
                            // token too late and never saw the '=' at all - both fixed)
                            if (t_[c9].text == "=") {
                                int bal9 = 0;
                                while (c9 < to) {
                                    const std::string& x9 = t_[c9].text;
                                    if (x9 == "(") ++bal9;
                                    else if (x9 == ")") {
                                        if (bal9 == 0) break;
                                        --bal9;
                                    }
                                    else if (bal9 == 0 && (x9 == "," || x9 == ";")) break;
                                    ++c9;
                                }
                                if (c9 + 3 < to && t_[c9].text == "," &&
                                    t_[c9 + 1].kind == ParserTok::Id &&
                                    (t_[c9 + 2].text == "=" || t_[c9 + 2].text == ";")) {
                                    if (piece[0] == 'v' || piece == "float" || piece == "int")
                                        scope_types_[t_[c9 + 1].text] = piece;
                                    c9 += 2;
                                    continue;
                                }
                                break;
                            }
                            break;
                        }
                    }
                }
                if (need_space) out += " ";
                out += piece;
                need_space = true;
                prev_word = piece;
                continue;
            }
            // numbers: the suffixes dropped (GLSL wants no 0.5f). A BARE integer in a
            // body float-context gains '.0' - HLSL's implicit int->float conversion does
            // not exist in GLSL ES ('vec2 * 1' was 'wrong operand types' in the proofs)
            if (tok.kind == ParserTok::Num) {
                std::string n = w;
                while (!n.empty() && (n.back() == 'f' || n.back() == 'F' || n.back() == 'u' || n.back() == 'U' || n.back() == 'l' || n.back() == 'L'))
                    n.pop_back();
                const bool bare_int = n.find_first_not_of("0123456789") == std::string::npos;
                bool keep_int = bracket_depth_ > 0 || prev_word == "." ||
                               prev_word == "%" || int_decl_ctx_ ||
                               int_array_ctx_ ||
                               (in_for_head_ && !for_float_);
                if (bare_int && w.find('x') == std::string::npos) {
                    // a hex literal 0x.. stays as-is (a bitmask)
                }
                const bool floatify = bare_int && !keep_int;
                if (floatify) n += ".0";
                if (bare_int && int_decl_ctx_) int_decl_ctx_ = false;
                if (need_space) out += " ";
                out += n;
                need_space = true;
                prev_word = n;
                continue;
            }
            // strings: not legal in a body - kept (a compile error the validator reports)
            if (tok.kind == ParserTok::Str) {
                if (need_space) out += " ";
                out += "\"" + w + "\"";
                need_space = true;
                continue;
            }
            // (the vector ternary '(x < 0.5) ? a : b': NOT rewritten - without type
            //  inference the scalar ternaries would break too. Curves' Formula 10 branch
            //  is the corpus's only one; its status line says the truth.)

            // the SCALAR-BOOL '&&'/'||' OPERAND: 'else if(TemporalRefine && Check <
            // bias)' with the config's '#define TemporalRefine 0' folded to a bare 0.0 -
            // HLSL's nonzero-is-true, GLSL needs bool. ONLY a lone Num that BEGINS the
            // operand (the group's '(' or another '&&'/'||' right before it): the num
            // wraps in fx_truthy and the '&&' itself flows on untouched (the SSSR proof -
            // an earlier form also ate the RHS).
            if ((w == "&&" || w == "||") && i >= 2 && bool_wrap_open_.empty() &&
                t_[i - 1].kind == ParserTok::Num && i >= from + 2) {
                const std::string& p2 = t_[i - 2].text;
                if (p2 == "(" || p2 == "&&" || p2 == "||" || p2 == "!" || p2 == "=") {
                    const std::size_t cut = marks_.count(i - 1) ? marks_[i - 1] : std::string::npos;
                    if (cut != std::string::npos && cut <= out.size()) {
                        out.resize(cut);
                        out += "fx_truthy(";
                        Nested(i - 1, i, out);
                        out += ") " + w + " ";
                        // (the '&&' emitted HERE; the for's own ++i (which every
                        //  'continue' runs) then moves past it - an extra ++i here would
                        //  skip the RHS's first token and ATE 'Check')
                        need_space = false;
                        prev_word = w;
                        continue;
                    }
                }
            }
            // the BOOL-VEC '&&'/'||': HLSL is componentwise ('banding_map && k <= t2'
            // in Deband); GLSL's && is scalar-only. The LHS was printed; cut back to the
            // bvec name, wrap both sides componentwise.
            if ((w == "&&" || w == "||") && i > from && t_[i - 1].kind == ParserTok::Id) {
                const std::string* bt = TypeOf(t_[i - 1].text);
                if (bt != nullptr && bt->rfind("bvec", 0) == 0) {
                    const std::string name2 = t_[i - 1].text;
                    const int comps2 = (*bt)[4] - '0';
                    // the RHS's span: to the ';' or ')' at this depth
                    std::size_t b1 = i + 1;
                    int d5 = 0;
                    while (b1 < to) {
                        const std::string& x5 = t_[b1].text;
                        if (x5 == "(") ++d5;
                        else if (x5 == ")") { if (d5 == 0) break; --d5; }
                        else if (d5 == 0 && (x5 == ";" || x5 == ",")) break;
                        ++b1;
                    }
                    const std::size_t cut = marks_.count(i - 1) ? marks_[i - 1] : std::string::npos;
                    if (cut != std::string::npos && cut <= out.size()) out.resize(cut);
                    out += "bvec" + std::to_string(comps2 > 0 && comps2 < 5 ? comps2 : 3) + "(";
                    const std::string op2 = (w == "&&") ? "&&" : "||";
                    for (int c2 = 0; c2 < comps2 && c2 < 4; ++c2) {
                        if (c2) out += ", ";
                        out += name2 + "." + std::string(1, "xyzw"[c2 < 4 ? c2 : 3]) + " " + op2 + " (";
                        EmitTokens(i + 1, b1, out);
                        out += ")";
                    }
                    out += ")";
                    i = b1 - 1;
                    need_space = false;
                    continue;
                }
            }
            // the float '%': GLSL has none - 'a % b' becomes mod(a, b). The LEFT operand
            // is already printed (the walk got here through it), so the walk truncates back
            // to where that operand began - the out-length checkpoints taken below.
            if (w == "%") {
                std::size_t b0 = i;
                int d = 0;
                while (b0 > from) {
                    const std::string& x = t_[b0 - 1].text;
                    if (x == ")") ++d;
                    else if (x == "(") {
                        if (d == 0) break;
                        --d;
                    } else if (d == 0 && (x == "," || x == ";" || x == "{" || x == "}" ||
                              x == "=" || x == "==" || x == "+" || x == "-" ||
                              x == "*" || x == "/")) break;
                    else if (d == 0 && (x == "return" || x == "if" || x == "else" ||
                              x == "while" || x == "for" || x == "case" || x == "?")) break;
                    --b0;
                }
                std::size_t b1 = i + 1;
                d = 0;
                while (b1 < to) {
                    const std::string& x = t_[b1].text;
                    if (x == "(") ++d;
                    else if (x == ")") {
                        if (d == 0) break;
                        --d;
                    } else if (d == 0 && (x == "," || x == ";" || x == "}" || x == "?" || x == ":")) break;
                    ++b1;
                }
                // the left operand's printed start: the checkpoint taken at token b0
                const std::size_t cut = marks_.count(b0) ? marks_[b0] : std::string::npos;
                if (cut != std::string::npos && cut <= out.size()) out.resize(cut);
                if (!out.empty() && (std::isalnum((unsigned char)out.back()) || out.back() == '_'))
                    out += " ";
                out += "mod(";
                EmitTokensF(b0, i, out);
                out += ", ";
                EmitTokensF(i + 1, b1, out);
                out += ")";
                i = b1 - 1;
                need_space = false;
                continue;
            }
            // the scalar->vec ASSIGN: 'x = luma' with a vec3 x (HLSL broadcasts; GLSL
            // rejects). The LHS name's declared type drives the wrap; the RHS must be all
            //  scalar (names in the scope map as float, scalar numbers, no vec ctors).
            if (w == "=" && i + 1 < to && !scope_types_.empty()) {
                // the LHS: an Id (possibly with swizzles) right before the '='
                std::size_t lhs_tok = i;
                std::string lhs_name;
                while (lhs_tok > from) {
                    const std::string& x5 = t_[lhs_tok - 1].text;
                    if (t_[lhs_tok - 1].kind == ParserTok::Id) { lhs_name = x5; break; }
                    if (x5 == "." || x5 == "]" || x5 == "[") { --lhs_tok; continue; }
                    break;
                }
                (void)lhs_tok;
                const std::string* lty4 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                // the SWIZZLE-PAIR assigned a BOOL expression: 'outbound.rg =
                // (a > 1 || b < 0);' - HLSL broadcasts the scalar bool as floats.
                // Wrapped: vec2(float(...)) when the LHS carries a multi-letter
                // swizzle (the TemporalFilter proof).
                if (i > from + 2 && t_[i - 1].kind == ParserTok::Id &&
                    t_[i - 2].text == "." && t_[i - 3].kind == ParserTok::Id &&
                    t_[i - 2 + 1].text.size() > 1) {
                    const std::string swz = t_[i - 1].text;
                    const std::string* base_ty = TypeOf(t_[i - 3].text);
                    bool rhs_bool = false;
                    for (std::size_t q7 = i + 1; q7 < to; ++q7) {
                        const std::string& x7 = t_[q7].text;
                        if (x7 == ";") break;
                        if (x7 == "&&" || x7 == "||" || x7 == "!" ||
                            ((x7 == "<" || x7 == ">" || x7 == "<=" || x7 == ">=" ||
                              x7 == "==" || x7 == "!="))) { rhs_bool = true; break; }
                    }
                    if (swz.size() > 1 && base_ty != nullptr &&
                        base_ty->rfind("vec", 0) == 0 && rhs_bool) {
                        const std::size_t comps = swz.size() < 4 ? swz.size() : 4;
                        out += "= " + std::string(*base_ty) + "(float(";
                        std::size_t r7 = i + 1;
                        while (r7 < to && t_[r7].text != ";") ++r7;
                        Nested(i + 1, r7, out);
                        out += "))";
                        (void)comps;
                        i = r7 - 1;
                        need_space = false;
                        continue;
                    }
                }
                if (lty4 != nullptr) {
                    const std::string lt = *lty4;
                    const bool bvec_init = lt.rfind("bvec", 0) == 0 && i + 2 < to &&
                        t_[i + 1].kind == ParserTok::Id &&
                        (t_[i + 1].text == "true" || t_[i + 1].text == "false") &&
                        t_[i + 2].text == ";";
                    const bool bool_scalar_init = lt == "bool" && i + 2 < to &&
                        t_[i + 1].kind == ParserTok::Num && t_[i + 2].text == ";";
                    // a BOOL assigned a FLOAT-VALUED CALL: 'mask = min(1 - outbound.r,
                    // mask);' - HLSL converts the float to its truth; GLSL needs the
                    // fx_truthy wrap (the TemporalFilter proof). min/max/clamp/step/
                    // saturate/lerp/dot/length - the float-returning set.
                    if (lt == "bool" && i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                        (t_[i + 1].text == "min" || t_[i + 1].text == "max" ||
                         t_[i + 1].text == "clamp" || t_[i + 1].text == "step" ||
                         t_[i + 1].text == "saturate" || t_[i + 1].text == "lerp" ||
                         t_[i + 1].text == "dot" || t_[i + 1].text == "length") &&
                        i + 2 < to && t_[i + 2].text == "(") {
                        std::size_t r9 = i + 3;
                        int d9 = 1;
                        while (r9 < to) {
                            const std::string& x9 = t_[r9].text;
                            if (x9 == "(") ++d9;
                            else if (x9 == ")") { --d9; if (d9 == 0) break; }
                            ++r9;
                        }
                        out += "= fx_truthy(";
                        Nested(i + 1, r9 + 1, out);
                        out += ");";
                        // (the ';' emitted HERE: the for's own ++i runs on every
                        //  continue, so i must NOT advance past it - an earlier
                        //  i = r9 + 1 skipped the ';' and glued the next statement)
                        i = r9 + 1;
                        need_space = true;
                        continue;
                    }
                    if (bool_scalar_init) {
                        // a BOOL assigned a NUMBER ('mask = 0;' - HLSL's nonzero-is-true,
                        // the TemporalFilter proof). Emit the truthy.
                        out += "= fx_truthy(";
                        std::string n6 = t_[i + 1].text;
                        while (!n6.empty() && (n6.back() == 'f' || n6.back() == 'F')) n6.pop_back();
                        out += n6 + ");";
                        i += 2;
                        need_space = true;
                        continue;
                    }
                    if (bvec_init) {
                        // the BVEC INIT: 'bvec3 banding_map = true;' - GLSL has no bool
                        // broadcast in an init (the Deband proof). Emit the ctor + its ';'
                        out += "= " + lt + "(" + t_[i + 1].text + ");";
                        i += 2;
                        need_space = true;   // (the ';' printed: a space before the next)
                        continue;
                    }
                    if (lt.size() == 4 && lt[0] == 'v') {   // vec2/vec3/vec4
                        // the RHS: up to ';' or ',' or ')' at depth 0
                        std::size_t r1 = i + 1;
                        int d5 = 0;
                        while (r1 < to) {
                            const std::string& x5 = t_[r1].text;
                            if (x5 == "(" || x5 == "[") ++d5;
                            else if (x5 == ")" || x5 == "]") { if (d5 == 0) break; --d5; }
                            else if (d5 == 0 && (x5 == ";" || x5 == ",")) break;
                            ++r1;
                        }
                        // the RHS all-scalar test: no vec-typed names, no vec ctors, no
                        // texture*() calls (their .rgb is a vec), no swizzles
                        bool all_scalar = true;
                        for (std::size_t q5 = i + 1; q5 < r1; ++q5) {
                            const ParserTok& t5 = t_[q5];
                            if (t5.kind == ParserTok::Id) {
                                if (FxIsType(t5.text) && t5.text != "float" && t5.text != "int" &&
                                    t5.text != "uint" && t5.text != "bool") { all_scalar = false; break; }
                                if (t5.text == "texture" || t5.text == "textureLod" ||
                                    t5.text == "textureOffset" || t5.text == "__fx_ldepth") { all_scalar = false; break; }
                                const std::string* st5 = TypeOf(t5.text);
                                // (a single-letter swizzle after it makes the read
                                //  scalar: 'color.r' - the LHS 'L = max(...)' wrap in
                                //  NGLighting's Tonemapper missed for this)
                                const bool swizz5 = q5 + 2 < r1 && t_[q5 + 1].text == "." &&
                                    t_[q5 + 2].text.size() == 1;
                                if (st5 && st5->size() == 4 && (*st5)[0] == 'v' && !swizz5) { all_scalar = false; break; }
                            }
                        }
                        if (all_scalar && r1 > i + 1) {
                            out += "= " + lt + "(";
                            Nested(i + 1, r1, out);
                            out += ")";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
            // the bool wrap's close: the ')' that matches the wrapped '('
            if (w == ")" && bool_paren_depth_ == 0 && !bool_wrap_open_.empty() && bool_wrap_open_.top()) {
                out += "))";
                bool_wrap_open_.pop();
                need_space = false;
                continue;
            }
            if (w == "(" && pending_bool_wrap_) {
                out += "(";
                out += "fx_truthy(";
                pending_bool_wrap_ = false;
                bool_wrap_open_.push(true);
                bool_paren_depth_ = 0;
                need_space = false;
                continue;
            }
            if (!bool_wrap_open_.empty() && bool_wrap_open_.top()) {
                if (w == "(") ++bool_paren_depth_;
                else if (w == ")") { if (bool_paren_depth_ > 0) --bool_paren_depth_; }
            }
            // the TYPE-SAFE vec compare: 'x < 0.5' with a scope-typed vec x ->
            // 'all(lessThan(x, vec3(0.5)))'. (the earlier shape-guess withdraw was about
            // SCALAR operands; the scope table proves the vec ones now). The LHS name's
            // TOKEN INDEX is what the span and the truncation both key on - the first
            // form scanned by POSITION and the span emitted empty ('lessThan(, vec3'
            // in the Curves proof).
            if (w == "<" || w == "<=" || w == ">" || w == ">=") {
                std::size_t lhs_tok = 0;
                std::string lhs_name;
                if (i > from && t_[i - 1].kind == ParserTok::Id) {
                    lhs_tok = i - 1;
                    lhs_name = t_[i - 1].text;
                }
                const std::string* lty8 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                if (lty8 != nullptr) {
                    const std::string lt8 = *lty8;
                    if (lt8.size() == 4 && lt8[0] == 'v') {
                        std::size_t r1 = i + 1;
                        int d8 = 0;
                        while (r1 < to) {
                            const std::string& x8 = t_[r1].text;
                            if (x8 == "(") ++d8;
                            else if (x8 == ")") { if (d8 == 0) break; --d8; }
                            else if (d8 == 0 && (x8 == ";" || x8 == "," || x8 == "?" ||
                                     x8 == ")" || x8 == "&" || x8 == "|")) break;
                            ++r1;
                        }
                        const std::string gop8 = (w == "<") ? "lessThan" : (w == "<=") ?
                            "lessThanEqual" : (w == ">") ? "greaterThan" : "greaterThanEqual";
                        const std::size_t cut8 = marks_.count(lhs_tok) ? marks_[lhs_tok] : std::string::npos;
                        if (cut8 != std::string::npos && cut8 <= out.size() && r1 > i + 1) {
                            out.resize(cut8);
                            out += "all(" + gop8 + "(";
                            Nested(lhs_tok, i, out);
                            out += ", " + lt8 + "(";
                            Nested(i + 1, r1, out);
                            out += ")))";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
            // the INT TRUNCATION: an assign to an int-typed local ('F.x = mod(frame,
            // 8.0)' with an ivec2 F - HLSL truncates, GLSL rejects the float).
            if ((w == "=" || w == "*=" || w == "+=" || w == "-=") && i + 1 < to) {
                std::size_t lhs_tok = i;
                std::string lhs_name;
                while (lhs_tok > from) {
                    const std::string& x7 = t_[lhs_tok - 1].text;
                    if (t_[lhs_tok - 1].kind == ParserTok::Id) {
                        // (an INDEXED name: 'offset [i] +=' - the Id inside the brackets
                        //  is the INDEX, not the LHS; keep walking to the array's name)
                        if (lhs_tok - 2 > from && t_[lhs_tok - 2].text == "[") { --lhs_tok; continue; }
                        lhs_name = x7;
                        break;
                    }
                    if (x7 == "." || x7 == "]" || x7 == "[") { --lhs_tok; continue; }
                    break;
                }
                const std::string* lty7 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                if (lty7 != nullptr) {
                    const std::string lt7 = *lty7;
                    if (lt7 == "int" || lt7[0] == 'i') {
                        std::size_t r1 = i + 1;
                        int d7 = 0;
                        while (r1 < to) {
                            const std::string& x7 = t_[r1].text;
                            if (x7 == "(") ++d7;
                            else if (x7 == ")") { if (d7 == 0) break; --d7; }
                            else if (d7 == 0 && (x7 == ";" || x7 == ",")) break;
                            ++r1;
                        }
                        if (r1 > i + 1) {
                            out += w == "=" ? "= int(" : "= int(";
                            Nested(i + 1, r1, out);
                            out += ")";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
            // the TERNARY's condition: 'GI ? a : b' with a non-bool condition (HLSL's
            // nonzero-is-true). The condition re-emits wrapped fx_truthy(...) - the span
            // goes back to the last statement boundary at depth 0.
            if (w == "?" && !ternary_handled_) {
                // the condition's start: scan back for the boundary
                std::size_t c0 = i;
                int d6 = 0;
                while (c0 > from) {
                    const std::string& x6 = t_[c0 - 1].text;
                    if (x6 == ")" || x6 == "]") ++d6;
                    else if (x6 == "(" || x6 == "[") { if (d6 == 0) break; --d6; }
                    else if (d6 == 0 && (x6 == ";" || x6 == "{" || x6 == "}" ||
                             x6 == "=" || x6 == "return" || x6 == "," ||
                             x6 == "(")) break;
                    --c0;
                }
                // the condition contains a compare? then it is already a bool
                bool has_cmp6 = false;
                for (std::size_t q6 = c0; q6 < i; ++q6) {
                    const std::string& x6 = t_[q6].text;
                    if (x6 == "==" || x6 == "!=" || x6 == "<" || x6 == ">" ||
                        x6 == "<=" || x6 == ">=" || x6 == "&&" || x6 == "||" || x6 == "?")
                        { if (x6 == "?") break; has_cmp6 = true; break; }
                }
                // (2.1.2) the MIXED-VECTOR ternary: 'cond ? scalar : vec' (UIMask's
                //  'bDisplayMask ? mask : color' - a float against a float4; GLSL
                //  demands matching types where HLSL widens). BOTH wraps are PENDING
                //  emits (the 2.1.1-style truncate-at-marks_ cannot cut what has not
                //  been written yet): at the '?' the branch heads are typed, the
                //  scalar side is marked, and the Id/Num branch emitters wrap it.
                {
                    std::size_t colon = i + 1;
                    int dq = 0;
                    while (colon < to) {
                        const std::string& xc = t_[colon].text;
                        if (xc == "(" || xc == "[") ++dq;
                        else if (xc == ")" || xc == "]") { if (dq == 0) { colon = to; break; } --dq; }
                        else if (dq == 0 && xc == ":") break;
                        else if (dq == 0 && xc == ";") { colon = to; break; }
                        ++colon;
                    }
                    if (colon < to && colon > i + 1 && pending_vec_wrap_.empty() &&
                        pending_true_wrap_.empty()) {
                        std::size_t tb = i + 1;
                        if (t_[tb].text != "(") {   // (a '(' head is a cast/nested group, not a branch head)
                        std::size_t fb = colon + 1;
                        if (fb < to && t_[fb].text != "(" && t_[fb].kind == ParserTok::Id) {
                            const std::string* tt = t_[tb].kind == ParserTok::Id ? TypeOf(t_[tb].text) : nullptr;
                            const std::string* ft = t_[fb].kind == ParserTok::Id ? TypeOf(t_[fb].text) : nullptr;
                            auto is_vec = [](const std::string* t) {
                                return t && t->size() == 4 && (*t)[0] == 'v' &&
                                       (*t)[3] >= '2' && (*t)[3] <= '4';
                            };
                            if (is_vec(ft) && tt && *tt == "float")
                                pending_true_wrap_ = *ft;   // (the '?' then ':' emit, the branch wraps at its head)
                            else if (is_vec(tt) && ft && *ft == "float")
                                pending_vec_wrap_ = *tt;
                        }
                        }
                    }
                }
                if (!has_cmp6 && c0 < i) {
                    const std::size_t cut6 = marks_.count(c0) ? marks_[c0] : std::string::npos;
                    if (cut6 != std::string::npos && cut6 <= out.size()) {
                        out.resize(cut6);
                        // (the boundary word 'return'/'='/'(' keeps its space: the wrap
                        // glues to it otherwise - 'returnfx_truthy(' in the proofs)
                        if (!out.empty() && (std::isalnum((unsigned char)out.back()) || out.back() == '_'))
                            out += " ";
                        out += "fx_truthy(";
                        Nested(c0, i, out);
                        out += ") ?";
                        ternary_handled_ = false;   // (a next '?' on the same line still works)
                        need_space = false;
                        continue;
                    }
                }
            }
            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {
                if (w == "(") ++for_depth_;
                else if (w == ")") {
                    --for_depth_;
                    if (for_depth_ <= 0) { in_for_head_ = false; for_float_ = false; }
                }
            }
            // the SCALAR SWIZZLE: 'saturate(...).rrr' with a scalar base (LumaSharpen's
            //  show_sharpen) - ES forbids a swizzle on a float. 'X.rrr' == vec3(X): the
            //  call is truncated back to its name token and re-emitted wrapped.
            if (w == "." && i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                t_[i + 1].text.size() >= 2 &&
                (t_[i + 1].text.find_first_not_of("rgba") == std::string::npos ||
                 t_[i + 1].text.find_first_not_of("xyzw") == std::string::npos) &&
                i > from && t_[i - 1].text == ")") {
                // find the call's head: back through the balanced ')' ... '('
                std::size_t p9 = i - 1;
                int d9 = 0;
                while (p9 > from) {
                    const std::string& x9 = t_[p9].text;
                    if (x9 == ")") ++d9;
                    else if (x9 == "(") { --d9; if (d9 == 0) break; }
                    --p9;
                }
                if (p9 > from && t_[p9 - 1].kind == ParserTok::Id) {
                    const std::string head9 = t_[p9 - 1].text;
                    static const std::set<std::string> kScalar9 = {"saturate", "abs",
                        "frac", "sin", "cos", "sqrt", "exp", "log", "inversesqrt", "floor",
                        "ceil", "min", "max", "clamp", "smoothstep"};
                    bool scalar_base9 = kScalar9.count(head9) > 0;
                    if (!scalar_base9) {   // (a USER function with a scalar return: DisplayDepth's
                        //  GetLinearizedDepth(...).xxx - the same ES rule, the table the proof)
                        for (const auto& fn9 : p_.functions)
                            if (fn9.name == head9 && fn9.ret == "float") { scalar_base9 = true; break; }
                    }
                    if (scalar_base9) {
                        const std::size_t cut9 = marks_.count(p9 - 1) ? marks_[p9 - 1] : std::string::npos;
                        if (cut9 != std::string::npos && cut9 <= out.size()) {
                            out.resize(cut9);
                            out += "vec3(";
                            Nested(p9 - 1, i, out);
                            out += ")";
                            i += 1;   // the swizzle token
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
            // the C-style cast '(float)x': the tokens '(' TYPE ')' - GLSL wants the
            // FUNCTION form 'float(x)'. The x is ONE primary: a name (with swizzles) or a
            // paren group - the cast's own ')' is injected after it (the source's cast
            // '(' and ')' are both swallowed: FilmGrain's ternary lost its way when the
            // pow's ')' was borrowed as the cast's close - the proof caught it)
            if (w == "(" && i + 2 < to && t_[i + 1].kind == ParserTok::Id &&
                FxIsType(t_[i + 1].text) && t_[i + 2].text == ")") {
                const std::string ct = FxTypeToGlsl(t_[i + 1].text);
                // the operand's end: an Id (with .swiz or [idx]) or a '(...)' group
                std::size_t e5 = i + 3;
                if (e5 < to && t_[e5].text == "(") {
                    int d5 = 0;
                    while (e5 < to) {
                        const std::string& x5 = t_[e5].text;
                        if (x5 == "(") ++d5;
                        else if (x5 == ")") { ++e5; --d5; if (d5 == 0) break; continue; }
                        ++e5;
                    }
                } else if (e5 < to && t_[e5].kind == ParserTok::Id) {
                    ++e5;   // the name itself
                    // then any .swiz / [idx] chain
                    while (e5 < to && (t_[e5].text == "." || t_[e5].text == "[")) {
                        ++e5;   // the '.' or '['
                        if (t_[e5 - 1].text == "[") {
                            while (e5 < to && t_[e5].text != "]") ++e5;
                            ++e5;   // the ']'
                        } else if (e5 < to) {
                            ++e5;   // the member
                        }
                    }
                }
                out += ct + "(";
                Nested(i + 3, e5, out);
                out += ")";
                i = e5 - 1;
                need_space = false;
                continue;
            }
                        // the '{' INITIALIZER LIST after a local array decl: 'vec2 offsets[4] =
            // {a, b, c, d};' has no ES form. Rewritten: the decl re-emitted as
            // 'TYPE name[N];' (the walk ALREADY printed 'TYPE name [ N ] =' - truncated
            // back to the type token's mark), then each element assigned in order.
            if (w == "{" && last_decl_.array && last_decl_.tok >= from) {
                // the list's span, its elements split at the list's own depth
                std::size_t k3 = i + 1;
                int d3 = 1;
                std::vector<std::size_t> commas;
                while (k3 < to) {
                    const std::string& x3 = t_[k3].text;
                    if (x3 == "(" || x3 == "[") ++d3;
                    else if (x3 == ")" || x3 == "]") --d3;
                    else if (x3 == "{") ++d3;
                    else if (x3 == "}") { --d3; if (d3 == 0) break; }
                    else if (d3 == 1 && x3 == ",") commas.push_back(k3);
                    ++k3;
                }
                // truncate the 'TYPE name [ N ] =' the walk already printed: back to the
                // TYPE token's mark (its position recorded by the last_decl_ tracking)
                const std::size_t cut = marks_.count(last_decl_.tok) ? marks_[last_decl_.tok] : std::string::npos;
                if (cut != std::string::npos && cut <= out.size()) {
                    out.resize(cut);
                    out += last_decl_.type + " " + FxSafeName(last_decl_.name) + "[";
                    out += last_decl_.count + "]; ";
                    // an INT array's elements stay INT (the floatify made 'RaySteps[0]
                    // = 17.0' and int = float broke - the BlueNoise proof)
                    int_array_ctx_ = (last_decl_.type == "int");
                    std::size_t start = i + 1;
                    for (std::size_t c3 = 0; c3 <= commas.size(); ++c3) {
                        const std::size_t stop = c3 < commas.size() ? commas[c3] : k3;
                        out += FxSafeName(last_decl_.name) + "[" + std::to_string(c3) + "] = ";
                        Nested(start, stop, out);
                        out += "; ";
                        start = stop + 1;
                    }
                    int_array_ctx_ = false;
                    i = k3;   // the '}' (the ';' after flows on)
                    need_space = true;
                    continue;
                }
            }
            // '!' on a non-bool (HLSL's nonzero-is-true): '!GI' -> '!fx_truthy(GI)'.
            // The operand: a name (with a swizzle) or a number right after.
            if (w == "!" && i + 1 < to &&
                (t_[i + 1].kind == ParserTok::Id || t_[i + 1].kind == ParserTok::Num)) {
                std::size_t e5 = i + 1;
                if (t_[e5].kind == ParserTok::Id) {
                    ++e5;
                    while (e5 < to && t_[e5].text == "." && e5 + 1 < to) e5 += 2;
                }
                out += "!fx_truthy(";
                Nested(i + 1, e5, out);
                out += ")";
                i = e5 - 1;
                need_space = false;
                continue;
            }
            // the loop ATTRIBUTE: '[unroll]' '[loop]' before a statement (NGLighting) -
            // GLSL has none; the whole bracket group is dropped
            if (w == "[" && i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                (t_[i + 1].text == "unroll" || t_[i + 1].text == "loop" ||
                 t_[i + 1].text == "branch" || t_[i + 1].text == "flatten") &&
                i + 2 < to && t_[i + 2].text == "]") {
                i += 2;
                need_space = false;
                continue;
            }
            // the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;
            else if (w == "]") {
                if (bracket_depth_ > 0) --bracket_depth_;
                if (bracket_depth_ == 0 && !last_decl_.name.empty()) {
                    // the count: the Num between this ']' and its '[' - scan back
                    std::size_t b4 = i;
                    std::string cnt;
                    while (b4 > from) {
                        const std::string& x4 = t_[b4 - 1].text;
                        if (x4 == "[") break;
                        if (t_[b4 - 1].kind == ParserTok::Num) cnt = x4;
                        --b4;
                    }
                    // ONLY A DECL'S OWN BRACKETS: the name right before the '[' must be
                    // the DECLARED name - a USE 'RayIncPreset[idx]' after a plain 'float
                    // RayInc' decl marked the wrong decl an array and the for-body's '{'
                    // then ate the loop (the SSSR proof). (b4 stops one PAST the '[': the
                    // scan breaks when t_[b4-1] is it.)
                    const std::size_t open_b = b4 - 1;   // the '[' itself
                    const bool names_decl =
                        open_b > from && t_[open_b - 1].kind == ParserTok::Id &&
                        t_[open_b - 1].text == last_decl_.name;
                    if (names_decl) {
                        last_decl_.count = cnt.empty() ? "4" : cnt;
                        last_decl_.array = true;
                    }
                }
            }
            // the SWIZZLE ON A SCALAR: 'HistoryLength.r' where HistoryLength is a
            // float out-param - HLSL swizzles scalars (s.xy = s); GLSL rejects ('scalar
            // swizzle not supported', the TemporalFilter proof). A PROVEN-scalar Id's
            // '.xx' pair drops entirely; a lone '.x' also drops.
            if (w == "." && i > from && i + 1 < to && t_[i - 1].kind == ParserTok::Id &&
                t_[i + 1].kind == ParserTok::Id && !FxIsType(t_[i - 1].text) &&
                !p_.HasFunction(t_[i - 1].text)) {
                const std::string* st2 = TypeOf(t_[i - 1].text);
                const bool member_like = t_[i + 1].text.size() <= 4 &&
                    t_[i + 1].text.find_first_not_of("xyzwrgba") == std::string::npos;
                if (st2 != nullptr && (*st2 == "float" || *st2 == "int" ||
                                       *st2 == "bool" || *st2 == "uint") && member_like) {
                    // (drop the '.' + the swizzle: the scalar reads as itself. The mark
                    //  of the '.' already printed? No - we are AT '.', nothing printed.)
                    ++i;
                    need_space = false;
                    prev_word = t_[i].text;
                    continue;
                }
            }
            // punctuation: no padding around . ( ) [ ] ; , and the ctor rule's paren
            if (w == "(" || w == ")" || w == "[" || w == "]" || w == "." || w == "," || w == ";") {
                if (w == ";") int_decl_ctx_ = false;
                out += w;
                need_space = (w == ";" || w == ",");
                prev_word = w;
                continue;
            }
            if (need_space) out += " ";
            out += w;
            need_space = true;
            prev_word = w;
        }
    }

    std::string RewriteInit(const std::string& init) {
        // a constant initializer: 'vec2 ( 0.5 , 0.5 )' -> 'vec2(0.5, 0.5)' - the re-lex
        std::vector<ParserTok> toks = Lex2(init);
        std::string out;
        bool sp = false;
        for (std::size_t i = 0; i < toks.size(); ++i) {
            const ParserTok& tok = toks[i];
            if (tok.kind == ParserTok::Id) {
                std::string piece = FxIsType(tok.text) ? FxTypeToGlsl(tok.text) : FxFlat(tok.text);
                if (sp) out += " ";
                out += piece;
                sp = !(i + 1 < toks.size() && toks[i + 1].text == "(");
                continue;
            }
            if (tok.kind == ParserTok::Num) {
                std::string n = tok.text;
                while (!n.empty() && (n.back() == 'f' || n.back() == 'F' || n.back() == 'u' || n.back() == 'U'))
                    n.pop_back();
                if (sp) out += " ";
                out += n;
                sp = true;
                continue;
            }
            if (tok.text == "(" || tok.text == ")" || tok.text == "[" || tok.text == "]" ||
                tok.text == "." || tok.text == "," || tok.text == ";") {
                out += tok.text;
                sp = tok.text == ";" || tok.text == ",";
                continue;
            }
            if (sp) out += " ";
            out += tok.text;
            sp = true;
        }
        return out;
    }
};

}  // namespace
}  // namespace reshade_fx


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
    bool from_file = false;     // a <source> picture: made once, never remade at a size change
};

// a file-declared texture's size spec: the annotation text ('BUFFER_WIDTH', '2 *
// BUFFER_WIDTH', 'BUFFER_WIDTH / 4', or a plain number). Kept as text at parse time
// (the picture's size is known only at Enhance), folded there. THE 2.1.2 FIX: the old
// folder was dead and the creation never happened - a multi-pass shader's RenderTargets
// were simply skipped, every pass of them (the user's log: 'the Reshades do not work').
struct DeclTexture {
    std::string name, file;      // file non-empty: a <source> picture
    std::string wtext = "BUFFER_WIDTH", htext = "BUFFER_HEIGHT";
    std::string format = "RGBA8";
    bool back_buffer = false;
    bool depth_stand_in = false;
};
struct Runtime {
    Model model;
    std::vector<TechniquePrograms> built;      // the techniques' programs (the enabled ones run)
    std::vector<LoadedTexture> textures;
    std::vector<DeclTexture> decls;      // every file-declared texture, size specs and all
    int decl_made_w = 0, decl_made_h = 0;  // the size the declared textures were made at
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
static std::string g_fx_dir;   // (the folder Load() was last given: the <source> pictures resolve here)
struct SourcePic { std::string name, file; };
static std::vector<SourcePic> g_source_pics;   // (every <source> texture the files declare)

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
    (void)base;   // (the picture's own size is the base: BUFFER_WIDTH/HEIGHT fold to it)
    // a real sum-of-terms: [+|-] term [+|-] term ...; a term: factor [*/ factor]...; a
    // factor: BUFFER_WIDTH | BUFFER_HEIGHT | a number. '(...)' stripped to spaces (the
    // forms the corpus uses are flat; a nested expr falls back to the picture's size)
    std::string e;
    for (char c : expr) e += (c == '(' || c == ')') ? ' ' : c;
    int sum = 0, sign = 1, product = 1;
    std::string id;
    bool have_term = false;
    auto flush_factor = [&]() {
        if (id.empty()) return;
        if (id == "BUFFER_WIDTH" || id == "BUFFER_HEIGHT") product *= picture_size;
        else product *= std::atoi(id.c_str());
        id.clear();
    };
    auto flush_term = [&]() {
        flush_factor();
        sum += sign * product;
        sign = 1, product = 1;
        have_term = true;
    };
    for (std::size_t i = 0; i < e.size(); ++i) {
        const char c = e[i];
        if (std::isdigit((unsigned char)c)) {
            while (i < e.size() && std::isdigit((unsigned char)e[i])) id += e[i++];
            --i;
        } else if (std::isalpha((unsigned char)c) || c == '_') {
            id += c;
        } else if (c == '*') {
            flush_factor();
        } else if (c == '/') {
            flush_factor();
            // the quotient: the next factor divides the term so far
            std::size_t j = i + 1;
            while (j < e.size() && (e[j] == ' ' || e[j] == '\t')) ++j;   // ('X / 4': the space first - the 2.1.2 test caught it: without this the den read empty and the 4 became a FACTOR)
            std::string den;
            while (j < e.size() && (std::isalnum((unsigned char)e[j]) || e[j] == '_')) {
                den += e[j];
                ++j;
            }
            i = j - 1;
            const int d = (den == "BUFFER_WIDTH" || den == "BUFFER_HEIGHT") ? picture_size
                          : std::atoi(den.c_str());
            if (d > 0) product /= d;
        } else if (c == '+' || c == '-') {
            flush_term();
            if (c == '-') sign = -1;
        } else if (c == ' ' || c == '\t') {
            flush_factor();   // (an implicit multiply: 'BUFFER_WIDTH BUFFER_HEIGHT')
        }
    }
    flush_term();
    return have_term && sum > 0 ? sum : picture_size;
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
// ---- the ReShade namespace's runtime side + the HLSL intrinsics GLSL lacks ----
uniform mediump sampler2D ReShade_BackBuffer;   // the picture being shaded
uniform vec2 __fx_pic_size;                      // BUFFER_WIDTH/HEIGHT as vec2
uniform vec2 __fx_pic_texel;                     // their reciprocals
uniform vec3 __fx_timer;                         // x: seconds, y: ms, z: the frame count
uniform vec2 __fx_cursor;
out vec4 ReShade_FragColor;                       // the pass's target (SV_Target)
float __fx_ldepth(vec2 uv) {                     // the depth STAND-IN: the picture's luma
    vec3 c = texture(ReShade_BackBuffer, uv).rgb;
    return dot(c, vec3(0.299, 0.587, 0.114));
}
// (the HLSL intrinsics, as true functions: GLSL has none of these forms)
float saturate(float x) { return clamp(x, 0.0, 1.0); }
vec2 saturate(vec2 x) { return clamp(x, vec2(0.0), vec2(1.0)); }
vec3 saturate(vec3 x) { return clamp(x, vec3(0.0), vec3(1.0)); }
vec4 saturate(vec4 x) { return clamp(x, vec4(0.0), vec4(1.0)); }
float rcp(float x) { return 1.0 / x; }
vec2 rcp(vec2 x) { return vec2(1.0) / x; }
vec3 rcp(vec3 x) { return vec3(1.0) / x; }
vec4 rcp(vec4 x) { return vec4(1.0) / x; }
float lerp(float a, float b, float t) { return mix(a, b, t); }
vec2 lerp(vec2 a, vec2 b, vec2 t) { return mix(a, b, t); }
vec3 lerp(vec3 a, vec3 b, vec3 t) { return mix(a, b, t); }
vec4 lerp(vec4 a, vec4 b, vec4 t) { return mix(a, b, t); }
vec3 lerp(vec3 a, vec3 b, float t) { return mix(a, b, t); }
vec4 lerp(vec4 a, vec4 b, float t) { return mix(a, b, t); }
vec2 lerp(vec2 a, vec2 b, float t) { return mix(a, b, t); }
// (the scalar-head/tail forms the corpus uses: luma -> vec3 mixes)
vec3 lerp(float a, vec3 b, float t) { return mix(vec3(a), b, t); }
vec3 lerp(vec3 a, float b, float t) { return mix(a, vec3(b), t); }
vec3 lerp(float a, vec3 b, vec3 t) { return mix(vec3(a), b, t); }
// (the vec ternary: (x < 0.5) ? a : b - the emitter rewrites this form at the token level)
vec3 lessThanSel(vec3 x, float e, vec3 a, vec3 b) { return x.x < e && x.y < e && x.z < e ? a : b; }
float frac(float x) { return fract(x); }
vec2 frac(vec2 x) { return fract(x); }
vec3 frac(vec3 x) { return fract(x); }
vec4 frac(vec4 x) { return fract(x); }
float ddx(float x) { return dFdx(x); }
vec2 ddx(vec2 x) { return dFdx(x); }
vec3 ddx(vec3 x) { return dFdx(x); }
vec4 ddx(vec4 x) { return dFdx(x); }
float ddy(float x) { return dFdy(x); }
vec2 ddy(vec2 x) { return dFdy(x); }
vec3 ddy(vec3 x) { return dFdy(x); }
vec4 ddy(vec4 x) { return dFdy(x); }
float mad(float a, float b, float c) { return a * b + c; }
vec2 mad(vec2 a, vec2 b, vec2 c) { return a * b + c; }
vec3 mad(vec3 a, vec3 b, vec3 c) { return a * b + c; }
vec4 mad(vec4 a, vec4 b, vec4 c) { return a * b + c; }
vec3 mul(mat3 m, vec3 v) { return v * m; }      // (HLSL's row-major: the order flips)
vec4 mul(mat4 m, vec4 v) { return v * m; }
// (the vec compare -> bool: HLSL's 'if (color > x)' with a vec color - GLSL needs a
//  named compare + any/all; the emitter wraps the EXPRESSION and inserts the op)
bool greaterThanAny(vec3 a, vec3 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec3 a, vec3 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec3 a, vec3 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec3 a, vec3 b) { return all(lessThan(a, b)); }
bool greaterThanAny(vec4 a, vec4 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec4 a, vec4 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec4 a, vec4 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec4 a, vec4 b) { return all(lessThan(a, b)); }
bool greaterThanAny(vec2 a, vec2 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec2 a, vec2 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec2 a, vec2 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec2 a, vec2 b) { return all(lessThan(a, b)); }
// (the int/float used as a bool: 'if (GI ? ...)' - HLSL's nonzero-is-true)
bool fx_truthy(bool x) { return x; }
bool fx_truthy(float x) { return x != 0.0; }
bool fx_truthy(int x) { return x != 0; }
bool fx_truthy(vec2 x) { return x.x != 0.0 || x.y != 0.0; }
bool fx_truthy(vec3 x) { return x.x != 0.0 || x.y != 0.0 || x.z != 0.0; }
bool fx_truthy(vec4 x) { return x.x != 0.0 || x.y != 0.0 || x.z != 0.0 || x.w != 0.0; }
// (the bvec forms: 'return banding_map ? a : b' wrapped the bvec cond in fx_truthy and no
//  overload matched - the Deband proof. HLSL's nonzero-is-true on a bool vector: ANY set)
bool fx_truthy(bvec2 x) { return x.x || x.y; }
bool fx_truthy(bvec3 x) { return x.x || x.y || x.z; }
bool fx_truthy(bvec4 x) { return x.x || x.y || x.z || x.w; }
)";

}  // namespace

// ---- the public API -------------------------------------------------------------

GLuint MakeShader(GLenum kind, const std::string& src, std::string& log);
void BuildFile(const Parser& parser, const std::vector<ParserTok>& toks,
               const std::string& fname, int file_index);

void Load(const char* dir) {
    g_fx_dir = dir;
    g_source_pics.clear();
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
        for (const auto& l : pp_log) RtLog(fname + ": " + l);
        // parse (the PREPROCESSED TOKENS, not a re-lexed render: the render glued numbers
        // and parens and the parser mis-split what the preprocessor already had right)
        File mf;
        mf.name = fname;
        mf.status = "parsing";
        const int fi = static_cast<int>(g_rt.model.files.size());
        g_rt.model.files.push_back(mf);
        std::vector<PpTok> pp_toks = pp.RunTokens(fname, src);
        std::vector<ParserTok> toks;
        toks.reserve(pp_toks.size());
        for (const auto& pt : pp_toks) {
            ParserTok t2;
            t2.kind = pt.kind == PpTok::Id ? ParserTok::Id : pt.kind == PpTok::Num ? ParserTok::Num
                    : pt.kind == PpTok::Str ? ParserTok::Str : ParserTok::Punct;
            t2.text = pt.text;
            toks.push_back(std::move(t2));
        }
        Parser parser(fname, toks, g_rt.model.log);
        const int tech_before = (int)g_rt.model.techniques.size();
        parser.Run(g_rt.model, fi);
        // (2.1.2) the saved enables BEFORE the build decision, keyed BY NAME: the 2.1.1
        //  index keys scrambled at every import (Tech_0 was whichever file sorted first,
        //  so 'on' turned on a different shader after a pack landed). 'Tech = dof.fx/DoF'
        //  is stable; the old Tech_<i> read as a fallback so a 2.1.1 save keeps meaning.
        for (std::size_t ti = tech_before; ti < g_rt.model.techniques.size(); ++ti) {
            const auto& t = g_rt.model.techniques[ti];
            const std::string fname = g_rt.model.files[fi].name;
            const bool on = app_setting_bool("ReShade", ("Tech = " + fname + "/" + t.name).c_str(),
                        app_setting_bool("ReShade", ("Tech_" + std::to_string(ti)).c_str(), false));
            g_rt.model.techniques[ti].enabled = on ? 1 : 0;
        }
        for (const auto& t : parser.textures) {
            DeclTexture d;
            d.name = t.name;
            d.file = t.file;
            d.wtext = t.width;
            d.htext = t.height;
            d.format = t.format;
            d.back_buffer = t.back_buffer;
            d.depth_stand_in = t.depth_stand_in;
            g_rt.decls.push_back(std::move(d));
        }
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
    // the techniques (2.1.1 ON-DEMAND: only the ENABLED ones build at Load - a big pack
    //  must not pay for its every shader at the start; a technique turned on later builds
    //  on its first toggle through EnsureBuilt, once, off the same parsed table)
    for (const auto& tech : parser.techniques) {
        bool enabled_now = false;
        for (const auto& t : g_rt.model.techniques)
            if (t.name == tech.name) { enabled_now = t.enabled != 0; break; }
        if (!enabled_now) continue;   // (parsed + listed, its program not compiled yet)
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
            // the uniforms of THIS FILE only (the emitter declared every file's - a
            // redefinition when two files share a name; the parse proved it)
            std::vector<Uniform> file_uniforms;
            for (const auto& u : g_rt.model.uniforms)
                if (u.file == file_index) file_uniforms.push_back(u);
            // emit
            Emitter em(toks, parser);
            std::string glsl = em.EmitFragment(*ps, needed, file_uniforms,
                                              parser.sources_, samplers, parser.statics_,
                                              samplers_of);
            // the helpers inserted after the '#version'/'precision' preamble (GLSL wants
            // the version first; the helpers are the ReShade namespace's runtime side)
            {
                const std::size_t at = glsl.find("precision highp int;\n");
                if (at != std::string::npos)
                    glsl.insert(at + std::strlen("precision highp int;\n"), std::string("\n") + kFxHelpers);
                else glsl = std::string(kFxHelpers) + "\n" + glsl;
            }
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
        if (tp.model_index >= 0) {
            g_rt.model.techniques[(std::size_t)tp.model_index].status = tp.status;
            g_rt.model.techniques[(std::size_t)tp.model_index].passes =
                ok ? (int)tech.passes.size() : 0;
        }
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

const Model& Get() { return g_rt.model; }

void Load(const char* dir);
static bool g_in_apply = false;   // (the lazy reload re-enters Apply: one reload, once)

void ApplyFromSettings(const char* section) {
    g_rt.model.on = app_setting_bool(section, "On", false);
    g_rt.any_enabled = false;
    for (std::size_t i = 0; i < g_rt.model.techniques.size(); ++i) {
        // (2.1.2) BY NAME first ('Tech = dof.fx/DoF'), the 2.1.1 index key as the
        //  fallback: an import must never re-point an existing 'on' at another shader
        const auto& t = g_rt.model.techniques[i];
        const std::string fname = t.file >= 0 && t.file < (int)g_rt.model.files.size()
                                  ? g_rt.model.files[(std::size_t)t.file].name : "";
        g_rt.model.techniques[i].enabled =
            app_setting_bool(section, ("Tech = " + fname + "/" + t.name).c_str(),
            app_setting_bool(section, ("Tech_" + std::to_string(i)).c_str(), false)) ? 1 : 0;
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
    // (2.1.1 on-demand) a technique turned on that was skipped at Load (off then) needs
    //  its program: one reload builds every ENABLED one. The parse is cheap; the compile
    //  is what costs, and it only ever runs for what is on.
    if (!g_in_apply && g_rt.any_enabled) {
        for (const auto& t : g_rt.model.techniques)
            if (t.enabled && t.passes == 0 && t.status.empty()) {
                if (!g_fx_dir.empty()) {
                    g_in_apply = true;
                    Load(g_fx_dir.c_str());
                    g_in_apply = false;
                    break;
                }
            }
    }
    // a change invalidates the picture gate (the next frame re-Enhances)
    g_rt.last_serial = 0;
}

std::vector<std::string> Log() { return g_rt.model.log; }

// glDrawBuffers is an ES3-core symbol Android's libGLESv2 does not export (the NDK's
// rule: core-from-ES3 comes through eglGetProcAddress - frame_gen.cpp's samplers and
// queries the same): resolved once, the first Enhance() call that needs MRT.
static void (*p_glDrawBuffers)(GLsizei, const GLenum*) = nullptr;
static void ResolveDrawBuffers() {
    if (p_glDrawBuffers == nullptr)
        p_glDrawBuffers = reinterpret_cast<void (*)(GLsizei, const GLenum*)>(eglGetProcAddress("glDrawBuffers"));
}

unsigned int Enhance(unsigned int picture_name, int picture_w, int picture_h) {
    // THE LAG FIX: nothing to do -> not one GL call (the 2.0.0 chain copied a dead chain)
    if (!g_rt.model.on || !g_rt.any_enabled || g_rt.built.empty()) return 0;
    if (picture_name == 0 || picture_w <= 0 || picture_h <= 0) return 0;
    ResolveDrawBuffers();   // (once: the MRT pass below needs it, the ES3 core's own rule)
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
        g_rt.decl_made_w = 0;   // (the declared ones remade at the new size below)
        // the declared textures too (the file's own sizes resolve here, at the picture's)
        // (freed and remade at every size change: a portrait rotation must not leak)
        for (auto& t : g_rt.textures)
            if (t.gl && !t.back_buffer && !t.from_file) glDeleteTextures(1, &t.gl);
        g_rt.textures.erase(std::remove_if(g_rt.textures.begin(), g_rt.textures.end(),
            [](const LoadedTexture& t) { return !t.from_file; }), g_rt.textures.end());
    }
    // the FILE-DECLARED textures (2.1.2: created here - they never were, and every
    // RenderTarget pass was skipped, dof's whole chain with them). The size specs fold
    // at the picture's own size (RtSizeOf); RGBA8 unless the file says RGBA16F; made
    // once a picture size, by name (same shape as the ping-pong pair above).
    if (g_rt.decl_made_w != picture_w || g_rt.decl_made_h != picture_h) {
        for (const auto& d : g_rt.decls) {
            if (d.back_buffer || d.depth_stand_in || !d.file.empty()) continue;  // (bound/live, or a <source> picture)
            if (std::any_of(g_rt.textures.begin(), g_rt.textures.end(),
                            [&](const LoadedTexture& lt) { return lt.name == d.name; }))
                continue;
            LoadedTexture lt;
            lt.name = d.name;
            const int tw = std::max(1, RtSizeOf(d.wtext, picture_w, picture_w));
            const int th = std::max(1, RtSizeOf(d.htext, picture_h, picture_h));
            glGenTextures(1, &lt.gl);
            glBindTexture(GL_TEXTURE_2D, lt.gl);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            const GLint internal = GlFormatOf(d.format);
            glTexImage2D(GL_TEXTURE_2D, 0, internal, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            lt.w = tw, lt.h = th;
            g_rt.textures.push_back(lt);
        }
        g_rt.decl_made_w = picture_w, g_rt.decl_made_h = picture_h;
    }
    // the <source> pictures (LUT.fx's lut.png): loaded ONCE from the fx folder, RGBA,
    // LINEAR + CLAMP (the format's own texture-copy semantics); a miss leaves the texture
    // empty and the shader's status line says the file's name (the technique still runs -
    // ReShade's own behaviour with a missing image)
    for (const auto& t : g_source_pics) {
            if (std::any_of(g_rt.textures.begin(), g_rt.textures.end(),
                            [&](const LoadedTexture& lt) { return lt.name == t.name; }))
                continue;
            LoadedTexture lt;
            lt.name = t.name;
            lt.from_file = true;
            std::vector<unsigned char> rgba;
            unsigned pw = 0, ph = 0;
            const std::string png = std::string(g_fx_dir) + "/" + t.file;
            if (lodepng::decode(rgba, pw, ph, png) == 0 && pw > 0 && ph > 0) {
                glGenTextures(1, &lt.gl);
                glBindTexture(GL_TEXTURE_2D, lt.gl);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (int)pw, (int)ph, 0, GL_RGBA,
                             GL_UNSIGNED_BYTE, rgba.data());
                lt.w = (int)pw, lt.h = (int)ph;
            } else {
                RtLog(t.file + ": not loaded (the fx folder has no such picture)");
            }
            g_rt.textures.push_back(lt);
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

    // the passes: every ENABLED technique, in the files' order. One pass = one draw:
    // the program bound, the samplers on their units (the back buffer 0, the file's own
    // 1..N), the uniforms fed (the UI values, the source semantics, the picture's size),
    // the destination bound (the technique's own RenderTargets, up to 4 as MRT, else the
    // ping-pong's other side), the viewport, the triangle.
    const unsigned long long now = SDL_GetTicks();
    g_rt.frame++;
    bool any_ran = false;
    // the pass FBOs: made once a size, reused (a pass's destination set is stable)
    static GLuint fbo_one = 0, fbo_mrt[4] = {0, 0, 0, 0};
    if (!fbo_one) {
        glGenFramebuffers(1, &fbo_one);
        for (int k = 0; k < 4; ++k) glGenFramebuffers(1, &fbo_mrt[k]);
    }
    // the source the pass READS: the ping-pong's side that holds the last result (the
    // first pass reads the picture, already copied into pp[0])
    GLuint src_tex = g_rt.pp[g_rt.pp_which];
    for (const auto& tp : g_rt.built) {
        if (tp.model_index < 0 || !tp.ok) continue;
        if (!g_rt.model.techniques[(std::size_t)tp.model_index].enabled) continue;
        for (std::size_t pi = 0; pi < tp.passes.size(); ++pi) {
            const auto& pass = tp.passes[pi];
            if (pass.program == 0) continue;
            glUseProgram(pass.program);
            // the samplers: unit 0 the source the pass reads (the back buffer by ReShade's
            // own name), then the file's own textures
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, src_tex);
            glUniform1i(glGetUniformLocation(pass.program, "ReShade_BackBuffer"), 0);
            for (std::size_t u = 0; u < pass.uniforms.size(); ++u) {
                // (the cached names/locations: the UI values and the source semantics)
                const std::string& uname = pass.uniforms[u];
                const GLint loc = pass.locations[u];
                if (loc < 0) continue;
                if (uname == "__fx_pic_size") glUniform2f(loc, (float)picture_w, (float)picture_h);
                else if (uname == "__fx_pic_texel") glUniform2f(loc, 1.0f / picture_w, 1.0f / picture_h);
                else if (uname == "__fx_timer") glUniform3f(loc, (float)(now / 1000.0), (float)(now % 1000), (float)g_rt.frame);
                else if (uname == "__fx_cursor") glUniform2f(loc, 0.0f, 0.0f);
                else {
                    // a UI uniform or a file static: the model's current value
                    for (const auto& mu : g_rt.model.uniforms)
                        if (mu.name == uname) {
                            glUniform1f(loc, mu.f[0]);   // (the vec uniforms: the
                            break;                        //  corpus's UI rows are scalar)
                        }
                    // the symbolic statics (the BUFFER_* readers): the picture's own
                    // numbers - a uniform float AspectRatio etc. the pass declared
                    // (the value is not in the model; leave the driver's 0 - a technique
                    // that reads it shows the truth in its status)
                }
            }
            // the destination: the technique's own RenderTargets (up to 4 - the Mali cap,
            //  BuildFile refused more), else the ping-pong's other side
            if (pass.rts > 0 && !pass.rt_names.empty()) {
                // the technique's own textures: made at Enhance's size (the names match
                //  the Load-time texture list; a miss means the file re-declared - skipped)
                GLuint targets[4] = {0, 0, 0, 0};
                int found = 0;
                for (int k = 0; k < pass.rts && k < 4; ++k) {
                    for (const auto& t : g_rt.textures)
                        if (t.name == pass.rt_names[(std::size_t)k] && !t.back_buffer) {
                            targets[k] = t.gl;
                            ++found;
                            break;
                        }
                }
                if (found == pass.rts && found > 0) {
                    glBindFramebuffer(GL_FRAMEBUFFER, fbo_mrt[found - 1]);
                    static const GLenum kAttachments[4] = {GL_COLOR_ATTACHMENT0,
                        GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
                    for (int k = 0; k < found; ++k)
                        glFramebufferTexture2D(GL_FRAMEBUFFER, kAttachments[k],
                                               GL_TEXTURE_2D, targets[k], 0);
                    if (p_glDrawBuffers != nullptr) p_glDrawBuffers(found, kAttachments);
                    if (pass.clear_targets)
                        for (int k = 0; k < found; ++k)
                            glClear(GL_COLOR_BUFFER_BIT);
                    glViewport(0, 0, picture_w, picture_h);
                } else {
                    continue;   // (a RenderTarget texture missing: the pass is a no-op)
                }
            } else {
                // the ping-pong: draw into the OTHER side; it becomes the next source
                const GLuint dst = g_rt.pp[1 - g_rt.pp_which];
                glBindFramebuffer(GL_FRAMEBUFFER, fbo_one);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                       GL_TEXTURE_2D, dst, 0);
                const GLenum attach0 = GL_COLOR_ATTACHMENT0;
                if (p_glDrawBuffers != nullptr) p_glDrawBuffers(1, &attach0);
                glViewport(0, 0, picture_w, picture_h);
                g_rt.pp_which = 1 - g_rt.pp_which;
                src_tex = dst;
            }
            glDrawArrays(GL_TRIANGLES, 0, 3);
            any_ran = true;
        }
    }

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
