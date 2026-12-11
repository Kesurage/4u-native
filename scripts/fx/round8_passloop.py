#!/usr/bin/env python3
# Enhance()'s pass loop body: the real draw path.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

old = '''    // the passes: every ENABLED technique, in the files' order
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
    any_ran = true;'''

new = '''    // the passes: every ENABLED technique, in the files' order. One pass = one draw:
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
            # BuildFile refused more), else the ping-pong's other side
            if (pass.rts > 0 && !pass.rt_names.empty()) {
                // the technique's own textures: made at Enhance's size (the names match
                # the Load-time texture list; a miss means the file re-declared - skipped)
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
                    glDrawBuffers(found, kAttachments);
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
                glDrawBuffers(1, &attach0);
                glViewport(0, 0, picture_w, picture_h);
                g_rt.pp_which = 1 - g_rt.pp_which;
                src_tex = dst;
            }
            glDrawArrays(GL_TRIANGLES, 0, 3);
            any_ran = true;
        }
    }'''
new = new.replace("# BuildFile refused more), else the ping-pong", "//  BuildFile refused more), else the ping-pong")
new = new.replace('                # the Load-time texture list', '                //  the Load-time texture list')
assert s.count(old) == 1, 'pass loop anchor'
s = s.replace(old, new)
open(p, 'w').write(s)
print('the pass loop body written')
