#!/usr/bin/env python3
# dbg7: probe the pending-true consumer at the Id branch.
s = open('/home/z/my-project/app_native/reshade_fx.cpp').read()
old = '''                if (!pending_true_wrap_.empty() && name.find("::") == std::string::npos &&
                    TypeOf(name) != nullptr && *TypeOf(name) == "float") {
                    const std::string vt = pending_true_wrap_;'''
assert s.count(old) == 1
new = '''                if (!pending_true_wrap_.empty()) {
                    const std::string* t7 = TypeOf(name);
                    fprintf(stderr, "[dbg7] consumer sees %s, pending=%s, TypeOf=%s\\n",
                            name.c_str(), pending_true_wrap_.c_str(),
                            t7 ? t7->c_str() : "null");
                }
''' + old
s = s.replace(old, new)
open('/tmp/dbg7.cpp', 'w').write(s)
print('dbg7 written')
