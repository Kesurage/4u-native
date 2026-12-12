#!/usr/bin/env python3
# The panel's reshade removal, done in ONE pass with verified anchors on the HEAD text.
import re

s = open('/home/z/my-project/app_native/settings_panel.cpp').read()

def cut_between(text, start_anchor, end_anchor, include_start=False):
    """Cut [start_anchor .. end_anchor) - both must be unique; keep end."""
    i = text.find(start_anchor)
    assert i >= 0, 'start not found: ' + start_anchor[:60]
    j = text.find(end_anchor, i)
    assert j > i, 'end not found: ' + end_anchor[:60]
    return text[:i] + text[j:]

def cut_block(text, open_anchor, from_char=None):
    """Cut from open_anchor to its matching close brace (or paren if from_char)."""
    i = text.find(open_anchor)
    assert i >= 0, 'block not found: ' + open_anchor[:60]
    start = text.find('{', i) if from_char is None else text.find(from_char, i)
    assert start >= 0
    depth, k = 0, start
    while k < len(text):
        if text[k] == '{': depth += 1
        elif text[k] == '}':
            depth -= 1
            if depth == 0: break
        k += 1
    assert k < len(text)
    return text[:i] + text[k+2:]

# 1. the include
s = s.replace('#include "reshade_fx.h"  // (2.0.0) the [ReShade] rows: the chain\'s own settings\n', '')

# 2. the MENU_PAGE line
s = cut_between(s, 'MENU_PAGE("graphics/reshade"', '\n', include_start=True)  # only the line
i = s.find('MENU_PAGE("graphics/reshade"')
j = s.find('\n', i) + 1
s = s[:i] + s[j:]

# 3. the page block: the fx comment .. the fx MENU_ENTRY line (NOT past it - picture_80 + the
#    colour page follow and must stay)
i = s.find('// (2.0.0) The ReShade FX page (graphics/reshade)')
assert i >= 0
j = s.find('MENU_ENTRY("graphics/reshade", 10, rows_graphics_reshade, reset_graphics_reshade);')
assert j > i
j2 = s.find('\n', j) + 1
s = s[:i] + s[j2:]
assert 'MENU_ENTRY("graphics/reshade"' not in s and 'MENU_PAGE("graphics/reshade"' not in s

# 4. the draft fields (246-255)
s = cut_between(s, '    // (2.0.0) [ReShade] the ReShade FX chain',
                '    // (1.0.2, S6) [Graphics] Upscale')

# 5. the load: d.fx_on .. the closing of that block + the uniform block after it
i = s.find('    d.fx_on = app_setting_bool(reshade_fx::kSection, "On", false);')
assert i >= 0
# the fx_tech block:
s = cut_block(s, '    {   // (2.1.2) by NAME first')
# the fx_on line:
s = s.replace('    d.fx_on = app_setting_bool(reshade_fx::kSection, "On", false);\n', '')
# the uniform block (comment + braces):
s = cut_block(s, "    {\n        // the uniform values in the model's order: Val_<i>")

# 6. the save rows: fx_on, the tech loop, the values loop
s = s.replace('    if (d.fx_on != o.fx_on) app_setting_set(reshade_fx::kSection, "On", d.fx_on ? "on" : "off");\n', '')
s = cut_block(s, '    {   // (2.1.2) both keys:')
s = cut_block(s, '    for (int i = 0; i < Draft::kFxValuesMax; ++i) {')

# 7. the apply-live block (1382-1385): a brace-less 3-line if + its single statement -
#    cut the comment (3 lines) + the if + the statement, leave the frame_gen line on.
i = s.find('    // (2.0.0) the FX chain re-reads the [ReShade] rows live')
assert i >= 0
k = s.find('reshade_fx::ApplyFromSettings(reshade_fx::kSection);', i)
assert k > i
m = s.find('\n', k) + 1
assert 'if (d.frame_gen != o.frame_gen)' in s[m:m+120]   # (the next line is the tail's own)
s = s[:i] + s[m:]

# 8. the reset block (fx_check/fx_val defaults):
for pat in ('s.draft.fx_check[i] = defaults().fx_check[i];', 's.draft.fx_val[i] = defaults().fx_val[i];'):
    s = s.replace('        ' + pat + '\n', '')
# and their loop headers if orphaned:
s = s.replace('    for (int i = 0; i < Draft::kFxValuesMax; ++i)\n', '')

# 9. any residual mentions:
left = [l for l in s.split('\n') if 'reshade' in l.lower() or 'kFx' in l or 'fx_tech' in l or 'fx_val' in l or 'fx_check' in l or 'fx_on' in l]
assert not left, left[:8]

open('/home/z/my-project/app_native/settings_panel.cpp', 'w').write(s)
print('the panel clean, one pass')
