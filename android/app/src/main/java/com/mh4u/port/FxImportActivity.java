package com.mh4u.port;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileWriter;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Settings -> Graphics & Audio -> ReShade FX -> Import a shader (app_native/settings_panel.cpp's ReShade page, through
 * GameActivity.showFxImport): the phone's file picker, as ImportActivity's, then a plate over the game while what was
 * picked lands in the user folder's fx/, where the runtime reads its shaders.
 *   - a .fx file: copied as itself (a shader's own file, the format the runtime compiles);
 *   - a .zip: every .fx entry in it taken out (a shader pack's own layout), plus the .fxh headers it needs beside them;
 *   - anything else: refused with the picker's own words.
 * The outcome goes to fx/import_result.txt beside them, which the settings read when the game comes back:
 *   ok / <name> [/ +N more]      or      error / <why> / <the system's words>
 * (reshade_fx::Import(source, fx_dir) is the native twin for a single file; the zip walk is this side's, as the mods'
 * - both end with the model re-read, so the ReShade page's FILES rows show what landed.)
 */
public class FxImportActivity extends Activity {
    private static final String TAG = "MH4U";
    private static final int PICK = 1;
    private static final long MAX_FILE = 8L << 20;  // (a shader is small; 8 MiB is far past generous)
    private static final int WINE = Color.rgb(38, 18, 14), CREAM = Color.rgb(240, 228, 200), GOLD = Color.rgb(226, 182, 92);

    private boolean es, busy;

    private File home() { return AppHome.home(this); }

    /** The user folder the game runs with: launch.txt's user=, else files/user (ImportActivity's own). */
    private File userDir() {
        File launch = new File(home(), "launch.txt");
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(launch), StandardCharsets.UTF_8))) {
            for (String l; (l = r.readLine()) != null; ) {
                if (l.startsWith("user=") && l.length() > 5) return new File(l.substring(5).trim());
            }
        } catch (IOException ignored) {
        }
        return new File(home(), "user");
    }

    private File fxDir() { return new File(userDir(), "fx"); }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(Color.TRANSPARENT));
        es = "es".equals(java.util.Locale.getDefault().getLanguage());
        if (state != null) return;  // (the picker is already up)
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("*/*");  // (a .fx or a .zip can come with any type the phone gives it)
        try {
            startActivityForResult(pick, PICK);
        } catch (ActivityNotFoundException e) {
            result("error\nunreadable\n" + oneLine(e.getMessage()) + "\n");
            finish();
        }
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (!busy) super.onBackPressed();  // (a copy under way finishes first)
    }

    @Override
    protected void onActivityResult(int request, int code, Intent data) {
        super.onActivityResult(request, code, data);
        if (request != PICK || code != RESULT_OK || data == null || data.getData() == null) {
            finish();  // (nothing chosen: nothing to say)
            return;
        }
        final Uri picked = data.getData();
        busy = true;
        showPlate();
        new Thread(() -> {
            String outcome;
            try {
                outcome = "ok\n" + importFx(picked) + "\n";
            } catch (IOException e) {
                Log.e(TAG, "fx import: " + e);
                outcome = "error\nunreadable\n" + oneLine(e.getMessage()) + "\n";
            }
            final String what = outcome;   // (a lambda capture must be effectively final)
            result(what);
            runOnUiThread(() -> {
                busy = false;
                // (2.1.2) a failure HOLDS its words on the plate - never a silent Done
                if (what.startsWith("ok")) plateDone(es ? "Hecho" : "Done");
                else {
                    String[] l = what.split("\\n", -1);
                    plateHold(es ? "Fallo: " : "Failed: " + (l.length > 2 ? l[2] : "?"));
                }
            });
        }, "fx-import").start();
    }

    /** A .fx copied as itself, or a .zip with every .fx (and the .fxh headers) taken out of it. */
    private String importFx(Uri picked) throws IOException {
        String name = displayName(picked);
        File dir = fxDir();
        if (!dir.exists() && !dir.mkdirs()) throw new IOException("the fx folder is not writable");
        if (name.toLowerCase(Locale.ROOT).endsWith(".zip") || name.toLowerCase(Locale.ROOT).endsWith(".reshade")) {
            List<String> taken = new ArrayList<>();
            try (ZipInputStream zip = new ZipInputStream(content(picked))) {
                ZipEntry entry;
                byte[] buf = new byte[8192];
                while ((entry = zip.getNextEntry()) != null) {
                    String base = new File(entry.getName()).getName();  // (a pack's own subfolders flattened)
                    if (entry.isDirectory()) continue;
                    String lower = base.toLowerCase(Locale.ROOT);
                    if (!lower.endsWith(".fx") && !lower.endsWith(".fxh") && !lower.endsWith(".h")
                            && !lower.endsWith(".png")) continue;
                    if (entry.getSize() > MAX_FILE) throw new IOException(base + ": too large");
                    File to = new File(dir, base);
                    try (FileOutputStream out = new FileOutputStream(to)) {
                        int got;
                        long total = 0;
                        while ((got = zip.read(buf)) > 0) {
                            total += got;
                            if (total > MAX_FILE) throw new IOException(base + ": too large");
                            out.write(buf, 0, got);
                        }
                    }
                    if (!taken.contains(base)) taken.add(base);
                }
            }
            if (taken.isEmpty()) throw new IOException("no .fx file in the zip");
            // (the .fx files first: they are what the runtime loads; the headers ride along)
            StringBuilder sb = new StringBuilder();
            int fxCount = 0;
            for (String t : taken) {
                if (t.toLowerCase(Locale.ROOT).endsWith(".fx")) {
                    if (sb.length() > 0) sb.append(" + ").append(t);
                    else sb.append(t);
                    fxCount++;
                }
            }
            if (fxCount == 0) return taken.get(0) + " (headers)";
            if (taken.size() > fxCount) sb.append(" +").append(taken.size() - fxCount).append(" more");
            return sb.toString();
        }
        // a single file: a shader's own .fx, or a picture a shader needs (a LUT table,
        // a noise texture - same folder, same name the shader's source= asks for)
        final String lower1 = name.toLowerCase(Locale.ROOT);
        if (!lower1.endsWith(".fx") && !lower1.endsWith(".png"))
            throw new IOException("not a .fx or .png file");
        try (InputStream in = content(picked);
             FileOutputStream out = new FileOutputStream(new File(dir, name))) {
            byte[] buf = new byte[8192];
            long total = 0;
            int got;
            while ((got = in.read(buf)) > 0) {
                total += got;
                if (total > MAX_FILE) throw new IOException(name + ": too large");
                out.write(buf, 0, got);
            }
        }
        return name;
    }

    /** The picker's own name for what was picked (OpenableColumns, as ImportActivity reads it). */
    private String displayName(Uri uri) throws IOException {
        try (android.database.Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int i = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                if (i >= 0 && c.getString(i) != null && c.getString(i).length() > 0) return c.getString(i);
            }
        } catch (Exception ignored) {
        }
        String path = uri.getLastPathSegment();
        if (path == null || path.isEmpty()) throw new IOException("no name");
        return path.substring(path.lastIndexOf('/') + 1);
    }

    private InputStream content(Uri uri) throws IOException { return getContentResolver().openInputStream(uri); }

    /** The outcome, where the settings read it when the game comes back. */
    private void result(String text) {
        File dir = fxDir();
        File tmp = new File(dir, "import_result.txt.tmp"), to = new File(dir, "import_result.txt");
        try (FileWriter w = new FileWriter(tmp)) {
            w.write(text);
            if (!tmp.renameTo(to)) throw new IOException("rename");
        } catch (IOException e) {
            Log.e(TAG, "fx import: " + e);
        }
    }

    // ---- the plate over the game (ImportActivity's own look)

    private TextView plateLabel;

    private void showPlate() {
        runOnUiThread(() -> {
            if (plateLabel != null) return;
            LinearLayout plate = new LinearLayout(this);
            plate.setOrientation(LinearLayout.VERTICAL);
            plate.setGravity(android.view.Gravity.CENTER);
            plate.setBackground(rounded(WINE, 6));
            plate.setPadding(dp(28), dp(20), dp(28), dp(20));
            LinearLayout.LayoutParams pl = new LinearLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.WRAP_CONTENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT);
            plateLabel = new TextView(this);
            plateLabel.setText(es ? "Importando el shader..." : "Importing the shader...");
            plateLabel.setTextColor(CREAM);
            plateLabel.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, 15);
            plate.addView(plateLabel, new LinearLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.WRAP_CONTENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT));
            FrameLayout root = new FrameLayout(this);
            root.addView(plate, new FrameLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.MATCH_PARENT,
                    android.view.Gravity.CENTER));
            setContentView(root);
        });
    }

    private void plateDone(String word) {
        TextView label = plateLabel;
        if (label != null) label.setText(word);
        getWindow().getDecorView().postDelayed(this::finish, 350);
    }

    /** A failure held for reading (3 s), in the failure colour. */
    private void plateHold(String word) {
        TextView label = plateLabel;
        if (label != null) {
            label.setTextColor(android.graphics.Color.rgb(255, 120, 100));
            label.setText(word);
        }
        getWindow().getDecorView().postDelayed(this::finish, 3000);
    }

    private android.graphics.drawable.GradientDrawable rounded(int color, float corner) {
        android.graphics.drawable.GradientDrawable g = new android.graphics.drawable.GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(corner));
        g.setStroke(dp(1), GOLD);
        return g;
    }

    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }

    /** The system's own words, one line (ImportActivity's oneLine). */
    private String oneLine(String text) {
        if (text == null) return "";
        String one = text.replace('\n', ' ').replace('\r', ' ').trim();
        return one.length() > 200 ? one.substring(0, 200) : one;
    }
}
