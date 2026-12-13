package com.mh4u.port;

import android.content.Context;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;
import java.util.Locale;

/**
 * (2.6.2) [Graphics] WindowScale in mh4u-app.ini - the height the app's own drawing surface is
 * made at (720/540), or native. The player asked for the honest Android way: the app's surface
 * itself smaller, the phone's compositor scaling it up - not a render scale inside the app
 * (2.6.1 tried that; it garbled the pictures the app draws into its own targets and it never
 * made the drawing any cheaper, because the window's buffer stayed the panel's own size).
 *
 * read() is called before the surface is created (SDLSurface's constructor), so the fixed size
 * is set before the first buffer is allocated - setFixedSize after a buffer exists forces the
 * surface to be re-created, which loses the GL context mid-game. The row's own help says it
 * takes effect at the next start of the app.
 */
public final class WindowScale {
    private WindowScale() {}

    /** The height in lines (720/540), 0 for the phone's own. */
    public static int read(Context c) {
        File ini = new File(AppHome.home(c), "mh4u-app.ini");
        String section = "";
        try (BufferedReader r = new BufferedReader(new FileReader(ini))) {
            for (String line; (line = r.readLine()) != null; ) {
                String t = line.trim();
                if (t.startsWith("[") && t.endsWith("]")) { section = t.substring(1, t.length() - 1).trim(); continue; }
                int eq = t.indexOf('=');
                if (eq <= 0 || !section.equalsIgnoreCase("Graphics")) continue;
                if (!t.substring(0, eq).trim().equalsIgnoreCase("WindowScale")) continue;
                String v = t.substring(eq + 1).trim().toLowerCase(Locale.ROOT);
                if (v.equals("720")) return 720;
                if (v.equals("540")) return 540;
                return 0;  // native, the versions before 2.6.1
            }
        } catch (IOException ignored) {
        }
        return 0;
    }
}
