#!/usr/bin/env python3
# ROUND 7: the emitter's name->type table (uniforms, statics, params) - the wraps key on it.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# (1) the table: filled in EmitFragment from the uniforms (u.type + components), the
# statics (sv.type), and the params (already in scope_types_). bools record 'bool' so the
# fx_truthy wrap skips them; floats record 'float'; vecs 'vecN'.
old = '''        // main: the pass's PS with the semantics wired. The vertex stage's v_uv must be'''
new = '''        // the NAME->TYPE table: every uniform and static the file declares (the wraps
        # key on it: a bool uniform must not wrap 'if(LinearConvert)' in fx_truthy -
        # NGLighting's proof - and the scalar->vec assign must not touch 'p = pix' where
        # pix is a vec2 static)
        global_types_.clear();
        for (const auto& u : uniforms) {
            if (u.components > 1) global_types_[u.name] = "vec" + std::to_string(u.components);
            else if (u.type == 'b') global_types_[u.name] = "bool";
            else if (u.type == 'i') global_types_[u.name] = "int";
            else global_types_[u.name] = "float";
        }
        for (const auto& sv : statics) global_types_[sv.name] = FxTypeToGlsl(sv.type);
        // main: the pass's PS with the semantics wired. The vertex stage's v_uv must be'''
new = new.replace('        # key on it', '        //  key on it').replace('        # NGLighting', '        //  NGLighting').replace("        # pix is", "        //  pix is")
assert s.count(old) == 1, '1: table fill anchor'
s = s.replace(old, new)

# the member
old2 = '''    std::map<std::string, std::string> scope_types_;   // name -> the GLSL type (local decls)'''
new2 = '''    std::map<std::string, std::string> scope_types_;   // name -> the GLSL type (local decls)
    std::map<std::string, std::string> global_types_;  // uniforms + statics (the wraps' key)'''
assert s.count(old2) == 1
s = s.replace(old2, new2)

# (2) every scope_types_ lookup ALSO consults global_types_. The cleanest: a helper.
# But the lookups are inline ('scope_types_.count(x)'). Add the merged lookup helper and
# replace the count/at patterns used by the wraps.
s = s.replace('''    std::map<std::string, std::string> global_types_;  // uniforms + statics (the wraps' key)''',
'''    std::map<std::string, std::string> global_types_;  // uniforms + statics (the wraps' key)
    // the merged lookup: a local's type first, then a global's (the wraps' single key)
    const std::string* TypeOf(const std::string& n) const {
        auto it = scope_types_.find(n);
        if (it != scope_types_.end()) return &it->second;
        auto it2 = global_types_.find(n);
        if (it2 != global_types_.end()) return &it2->second;
        return nullptr;
    }''')

# now rewrite the wrap lookups to use TypeOf:
# (a) the bool-ctx wrap (if/while): skip when the group's single Id is a bool type
old3 = '''                if ((name == "if" || name == "while") && i + 1 < to && t_[i + 1].text == "(") {
                    // scan the group: if it contains a compare op at depth 1, leave it
                    std::size_t k2 = i + 2;
                    int d2 = 1;
                    bool has_cmp = false, has_amp = false;
                    while (k2 < to) {
                        const std::string& x2 = t_[k2].text;
                        if (x2 == "(") ++d2;
                        else if (x2 == ")") { --d2; if (d2 == 0) break; }
                        else if (d2 == 1 && (x2 == "==" || x2 == "!=" || x2 == "<" ||
                                 x2 == ">" || x2 == "<=" || x2 == ">=")) has_cmp = true;
                        else if (d2 == 1 && (x2 == "&&" || x2 == "||")) has_amp = true;
                        ++k2;
                    }
                    if (!has_cmp && !has_amp) pending_bool_wrap_ = true;
                }'''
new3 = '''                if ((name == "if" || name == "while") && i + 1 < to && t_[i + 1].text == "(") {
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
                }'''
assert s.count(old3) == 1, '3: bool skip anchor'
s = s.replace(old3, new3)

# (b) the scalar->vec assign: the LHS lookup through TypeOf; skip when the RHS contains a
# global vec/static (like 'pix'):
old4 = '''                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt = scope_types_.at(lhs_name);
                    if (lt.size() == 4 && lt[0] == 'v') {   // vec2/vec3/vec4'''
new4 = '''                const std::string* lty4 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                if (lty4 != nullptr) {
                    const std::string lt = *lty4;
                    if (lt.size() == 4 && lt[0] == 'v') {   // vec2/vec3/vec4'''
assert s.count(old4) == 1, '4: assign lookup anchor'
s = s.replace(old4, new4)
# the all-scalar test inside must ALSO consult TypeOf for the RHS names:
# (c) the type-safe vec compare + the pow-second + the int-trunc lookups through TypeOf:
old6 = '''                if (i > from && t_[i - 1].kind == ParserTok::Id) {
                    lhs_tok = i - 1;
                    lhs_name = t_[i - 1].text;
                }
                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt8 = scope_types_.at(lhs_name);'''
new6 = '''                if (i > from && t_[i - 1].kind == ParserTok::Id) {
                    lhs_tok = i - 1;
                    lhs_name = t_[i - 1].text;
                }
                const std::string* lty8 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                if (lty8 != nullptr) {
                    const std::string lt8 = *lty8;'''
assert s.count(old6) == 1, '6: compare lookup'
s = s.replace(old6, new6)
# the pow-second's first-arg lookup:
old7 = '''                        if ((second_scalar_num || second_scalar_id) &&
                            t_[i + 2].kind == ParserTok::Id &&
                            scope_types_.count(t_[i + 2].text) &&
                            scope_types_.at(t_[i + 2].text).size() == 4 &&
                            scope_types_.at(t_[i + 2].text)[0] == 'v') {
                            const std::string vt = scope_types_.at(t_[i + 2].text);'''
new7 = '''                        const std::string* vty7 = (second_scalar_num || second_scalar_id) &&
                            t_[i + 2].kind == ParserTok::Id ? TypeOf(t_[i + 2].text) : nullptr;
                        if (vty7 != nullptr && vty7->size() == 4 && (*vty7)[0] == 'v') {
                            const std::string vt = *vty7;'''
assert s.count(old7) == 1, '7: pow lookup'
s = s.replace(old7, new7)
# the int-trunc's lookup:
old8 = '''                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt7 = scope_types_.at(lhs_name);
                    if (lt7 == "int" || lt7[0] == 'i') {'''
new8 = '''                const std::string* lty7 = lhs_name.empty() ? nullptr : TypeOf(lhs_name);
                if (lty7 != nullptr) {
                    const std::string lt7 = *lty7;
                    if (lt7 == "int" || lt7[0] == 'i') {'''
assert s.count(old8) == 1, '8: int-trunc lookup'
s = s.replace(old8, new8)

open(p, 'w').write(s)
print('round 7 applied')
