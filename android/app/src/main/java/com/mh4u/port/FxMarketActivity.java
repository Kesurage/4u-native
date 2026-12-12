package com.mh4u.port;

import android.app.Activity;
import android.graphics.Color;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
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
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Settings -> Graphics & Audio -> ReShade FX -> Get the official pack (the panel's marketplace rows, through
 * GameActivity.showFxMarket): crosire's own shader pack (github.com/crosire/reshade-shaders, the slim branch - the
 * format's own authors), downloaded over the game and unpacked STRAIGHT into the user folder's fx/.
 *
 * THE 2.1.2 FIXES (the user's report: "the market does not work either"):
 *  - codeload.github.com DIRECT (the 2.1.1 api.github.com hop answers 403 to a request with no User-Agent header -
 *    Java's HttpURLConnection sends none by default - and the plate said "Done" over a failed download);
 *  - a real User-Agent on every request;
 *  - a failure HOLDS its text on the plate (3 s) - never a silent Done;
 *  - the outcome file written through the .tmp+rename ImportActivity uses (an atomic write: the panel never reads
 *    a half-written result), its 'ok' line naming what landed.
 * The back press is eaten while a download runs so the plate is never left behind a half-fetched pack.
 */
public class FxMarketActivity extends Activity {
    private static final String TAG = "MH4U";
    /** crosire's own pack, the slim branch their repo names default, fetched from codeload directly (no API hop). */
    private static final String PACK_URL =
            "https://codeload.github.com/crosire/reshade-shaders/zip/refs/heads/slim";
    /** Java's HttpURLConnection sends NO User-Agent by default, and GitHub's edge answers 403 without one. */
    private static final String USER_AGENT = "MH4U-for-Android/2.1.2 (the ReShade FX pack fetcher)";
    private static final long MAX_FILE = 8L << 20, MAX_PACK = 64L << 20;
    private static final int WINE = Color.rgb(38, 18, 14), CREAM = Color.rgb(240, 228, 200), GOLD = Color.rgb(226, 182, 92);

    private boolean es, busy;
    private TextView plate;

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

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(Color.TRANSPARENT));
        es = "es".equals(Locale.getDefault().getLanguage());
        if (state != null) return;   // (a download already going: the plate is back with it)
        download();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() {
        if (!busy) super.onBackPressed();   // (a download under way finishes first)
    }

    private void download() {
        busy = true;
        showPlate(es ? "Bajando el paquete oficial..." : "Downloading the official pack...");
        new Thread(() -> {
            String outcome;
            try {
                outcome = "ok\n" + fetchPack() + "\n";
            } catch (IOException e) {
                Log.e(TAG, "fx market: " + e);
                outcome = "error\nunreadable\n" + oneLine(e.getMessage()) + "\n";
            }
            result(outcome);
            runOnUiThread(() -> {
                busy = false;
                plateDone();
            });
        }, "fx-market").start();
    }

    /** The zip pulled and unpacked into fx/: the .fx/.fxh/.png entries, the folders flattened. */
    private String fetchPack() throws IOException {
        File dir = userDir();
        File fx = new File(dir, "fx");
        if (!fx.exists() && !fx.mkdirs()) throw new IOException("the fx folder is not writable");
        File tmp = File.createTempFile("pack", ".zip", fx);
        try {
            long total = 0;
            int hops = 0;
            String url = PACK_URL;
            InputStream in = null;
            // the redirect hops, followed by hand as the builder's own downloads do
            while (hops++ < 5) {
                HttpURLConnection http = (HttpURLConnection) new URL(url).openConnection();
                http.setInstanceFollowRedirects(true);
                http.setConnectTimeout(15000);
                http.setReadTimeout(60000);
                http.setRequestProperty("User-Agent", USER_AGENT);
                int code = http.getResponseCode();
                String next = http.getHeaderField("Location");
                if (code >= 300 && code < 400 && next != null) {
                    http.disconnect();
                    url = next.startsWith("/") ? new URL(new URL(url), next).toString() : next;
                    continue;
                }
                if (code != HttpURLConnection.HTTP_OK) throw new IOException("HTTP " + code + " (" + new URL(url).getHost() + ")");
                in = http.getInputStream();
                break;
            }
            if (in == null) throw new IOException("too many redirects");
            try (FileOutputStream out = new FileOutputStream(tmp)) {
                byte[] buf = new byte[16384];
                int got;
                while ((got = in.read(buf)) > 0) {
                    total += got;
                    if (total > MAX_PACK) throw new IOException("the pack is bigger than expected");
                    out.write(buf, 0, got);
                }
            }
            // unpack: only the entries the runtime reads, flattened
            List<String> taken = new ArrayList<>();
            try (ZipInputStream zip = new ZipInputStream(new FileInputStream(tmp))) {
                ZipEntry entry;
                byte[] buf = new byte[8192];
                while ((entry = zip.getNextEntry()) != null) {
                    if (entry.isDirectory()) continue;
                    String base = new File(entry.getName()).getName();
                    String lower = base.toLowerCase(Locale.ROOT);
                    if (!lower.endsWith(".fx") && !lower.endsWith(".fxh") && !lower.endsWith(".png") && !lower.endsWith(".h"))
                        continue;
                    if (entry.getSize() > MAX_FILE) throw new IOException(base + ": too large");
                    File to = new File(fx, base);
                    try (FileOutputStream out = new FileOutputStream(to)) {
                        int got;
                        long size = 0;
                        while ((got = zip.read(buf)) > 0) {
                            size += got;
                            if (size > MAX_FILE) throw new IOException(base + ": too large");
                            out.write(buf, 0, got);
                        }
                    }
                    if (!taken.contains(base)) taken.add(base);
                }
            }
            int fxCount = 0;
            for (String t : taken) if (t.toLowerCase(Locale.ROOT).endsWith(".fx")) fxCount++;
            if (fxCount == 0) throw new IOException("the pack held no .fx file");
            return "the official pack (" + fxCount + " shaders" + (taken.size() > fxCount ? " +" + (taken.size() - fxCount) + " files" : "") + ")";
        } finally {
            tmp.delete();
        }
    }

    /** The outcome, where the settings read it when the game comes back (Import's own atomic write). */
    private void result(String text) {
        File dir = new File(userDir(), "fx");
        File tmp = new File(dir, "import_result.txt.tmp"), to = new File(dir, "import_result.txt");
        try (FileWriter w = new FileWriter(tmp)) {
            w.write(text);
            if (!tmp.renameTo(to)) throw new IOException("rename");
        } catch (IOException e) {
            Log.e(TAG, "fx market: " + e);
        }
    }

    // ---- the plate over the game (ImportActivity's own look)

    private void showPlate(String word) {
        runOnUiThread(() -> {
            LinearLayout p = new LinearLayout(this);
            p.setOrientation(LinearLayout.VERTICAL);
            p.setGravity(Gravity.CENTER);
            p.setBackground(rounded(WINE, 6));
            p.setPadding(dp(28), dp(20), dp(28), dp(20));
            plate = new TextView(this);
            plate.setText(word);
            plate.setTextColor(CREAM);
            plate.setTextSize(android.util.TypedValue.COMPLEX_UNIT_SP, 15);
            p.addView(plate, new LinearLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.WRAP_CONTENT, android.view.ViewGroup.LayoutParams.WRAP_CONTENT));
            FrameLayout root = new FrameLayout(this);
            root.addView(p, new FrameLayout.LayoutParams(
                    android.view.ViewGroup.LayoutParams.MATCH_PARENT, android.view.ViewGroup.LayoutParams.MATCH_PARENT,
                    Gravity.CENTER));
            setContentView(root);
        });
    }

    /** The verdict on the plate: a success flashes, a FAILURE HOLDS for 3 s (never a silent Done over a 403). */
    private void plateDone() {
        TextView label = plate;
        String outcomeText = readOutcome();
        if (label != null && outcomeText != null) {
            String[] lines = outcomeText.split("\n", -1);
            boolean ok = lines.length > 0 && lines[0].equals("ok");
            label.setTextColor(ok ? CREAM : Color.rgb(255, 120, 100));
            String what = lines.length > 2 ? lines[2] : (lines.length > 1 ? lines[1] : "");
            label.setText((ok ? "" : (es ? "Fallo: " : "Failed: ")) + what);
        }
        getWindow().getDecorView().postDelayed(this::finish, 3000);
    }

    /** The outcome just written (the plate's own text), or null if the write failed. */
    private String readOutcome() {
        try (BufferedReader r = new BufferedReader(new InputStreamReader(
                new FileInputStream(new File(new File(userDir(), "fx"), "import_result.txt")), StandardCharsets.UTF_8))) {
            StringBuilder sb = new StringBuilder();
            for (String l; (l = r.readLine()) != null; ) sb.append(l).append('\n');
            return sb.length() > 0 ? sb.toString() : null;
        } catch (IOException e) {
            return null;
        }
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
