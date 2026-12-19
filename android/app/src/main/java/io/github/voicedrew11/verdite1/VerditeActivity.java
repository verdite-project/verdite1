package io.github.voicedrew11.verdite1;

import android.app.PendingIntent;
import android.content.ActivityNotFoundException;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.MediaStore;
import android.provider.Settings;
import android.system.ErrnoException;
import android.system.Os;
import android.util.Log;
import android.view.HapticFeedbackConstants;

import androidx.appcompat.view.ContextThemeWrapper;

import com.google.android.material.dialog.MaterialAlertDialogBuilder;

import org.libsdl.app.SDLActivity;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.RandomAccessFile;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

// SDL's activity, which loads libSDL3.so and libmain.so and runs the game's main on its own thread.
public class VerditeActivity extends SDLActivity {
    private static final int DOWNLOAD_TRIES = 3;
    private static final int CONNECT_TIMEOUT_MS = 20_000;
    private static final int READ_TIMEOUT_MS = 60_000;
    // What an intent can carry stays well under Android's limit of about a megabyte.
    private static final int REPORT_SHARED_BYTES = 128 * 1024;
    private static final int LOG_SHARED_BYTES = 64 * 1024;

    // The command line and environment, for agents and tests:
    // adb shell am start -n io.github.voicedrew11.verdite1/.VerditeActivity -e args "--skip-intro" -e env "KF_SHELL=1"
    // SDL asks for the arguments on the game's thread just before main, so the environment is set by then.
    // RecompLauncher says it started the game with an extra, where a desktop gets an environment variable.
    @Override
    protected String[] getArguments() {
        if ("1".equals(getIntent().getStringExtra("RECOMPLAUNCHER")))
            setEnvironment("RECOMPLAUNCHER", "1");
        for (String entry : words(getIntent().getStringExtra("env"))) {
            int equals = entry.indexOf('=');
            if (equals <= 0)
                continue;
            setEnvironment(entry.substring(0, equals), entry.substring(equals + 1));
        }
        return words(getIntent().getStringExtra("args"));
    }

    private static void setEnvironment(String name, String value) {
        try {
            Os.setenv(name, value, true);
        } catch (ErrnoException e) {
            Log.w("Verdite1", "cannot set " + name + ": " + e);
        }
    }

    // From the game thread (port/platform/crash.cpp): the last run crashed or hung. A phone has no
    // folder a player can open, so the report goes out through the system's share sheet.
    public void showCrashNotice(String title, String message, String folder) {
        runOnUiThread(() -> new MaterialAlertDialogBuilder(new ContextThemeWrapper(this, R.style.Theme_Verdite_Settings))
                .setTitle(title)
                .setMessage(message)
                .setPositiveButton("Share report", (dialog, which) -> shareReport(folder))
                .setNeutralButton("Close", null)
                .setOnDismissListener(dialog -> mSurface.requestFocus())
                .show());
    }

    private void shareReport(String folder) {
        String text = tailOf(new File(folder, "report.txt"), REPORT_SHARED_BYTES)
                + "\n== kf.log (the end)\n" + tailOf(new File(folder, "kf.log"), LOG_SHARED_BYTES);
        Intent send = new Intent(Intent.ACTION_SEND)
                .setType("text/plain")
                .putExtra(Intent.EXTRA_SUBJECT, "Verdite1 crash report")
                .putExtra(Intent.EXTRA_TEXT, text);
        try {
            startActivity(Intent.createChooser(send, "Share report"));
        } catch (ActivityNotFoundException e) {
            Log.w("Verdite1", "nothing to share the report with: " + e);
        }
    }

    // From the game thread (port/ext/report_hand_over_android.cpp): a problem report's zip copied into
    // Downloads/Verdite1, where the browser's file picker finds it for the issue form. MediaStore asks for
    // no permission. Where it went ("Download/Verdite1/<name>"), or "" when it could not be copied.
    public String saveReportToDownloads(String path) {
        File zip = new File(path);
        String folder = Environment.DIRECTORY_DOWNLOADS + "/Verdite1";
        ContentValues values = new ContentValues();
        values.put(MediaStore.MediaColumns.DISPLAY_NAME, zip.getName());
        values.put(MediaStore.MediaColumns.MIME_TYPE, "application/zip");
        values.put(MediaStore.MediaColumns.RELATIVE_PATH, folder);
        values.put(MediaStore.MediaColumns.IS_PENDING, 1);
        ContentResolver resolver = getContentResolver();
        Uri item;
        try {
            item = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, values);
        } catch (RuntimeException e) {
            Log.w("Verdite1", "report into Downloads: " + e);
            return "";
        }
        if (item == null)
            return "";
        try (InputStream in = new FileInputStream(zip); OutputStream out = resolver.openOutputStream(item)) {
            if (out == null)
                throw new IOException("no stream into Downloads");
            byte[] chunk = new byte[64 * 1024];
            for (int got = in.read(chunk); got >= 0; got = in.read(chunk))
                out.write(chunk, 0, got);
        } catch (IOException | RuntimeException e) {
            Log.w("Verdite1", "report into Downloads: " + e);
            resolver.delete(item, null, null);
            return "";
        }
        values.clear();
        values.put(MediaStore.MediaColumns.IS_PENDING, 0);
        resolver.update(item, values, null, null);
        return folder + "/" + zip.getName();
    }

    // The last mostBytes of a file, as text; a line saying so if it cannot be read.
    private static String tailOf(File file, int mostBytes) {
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            int size = (int) Math.min(length, mostBytes);
            byte[] bytes = new byte[size];
            in.seek(length - size);
            in.readFully(bytes);
            return new String(bytes, StandardCharsets.UTF_8);
        } catch (IOException e) {
            return "(cannot read " + file.getName() + ": " + e + ")";
        }
    }

    private void openPage(String url) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (ActivityNotFoundException e) {
            Log.w("Verdite1", "no browser for " + url + ": " + e);
        }
    }

    // From the game thread (port/platform/touch.cpp): a button on the screen went down. The
    // phone's own key click, as the system's "touch feedback" setting allows.
    public void feelButtonPress() {
        runOnUiThread(() -> mSurface.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY));
    }

    // From a language task's thread or the game's (port/platform/patch_download_android.cpp): the
    // file at an https URL, or null. The game checks what it gets.
    public byte[] downloadFile(String url, int mostBytes) {
        for (int attempt = 1; attempt <= DOWNLOAD_TRIES; attempt++) {
            try {
                return fetch(url, mostBytes);
            } catch (IOException e) {
                Log.w("Verdite1", "download, try " + attempt + ": " + e);
            }
        }
        return null;
    }

    private static byte[] fetch(String url, int mostBytes) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        try {
            connection.setConnectTimeout(CONNECT_TIMEOUT_MS);
            connection.setReadTimeout(READ_TIMEOUT_MS);
            int status = connection.getResponseCode();
            if (status != HttpURLConnection.HTTP_OK)
                throw new IOException("HTTP " + status);
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] chunk = new byte[64 * 1024];
            try (InputStream in = connection.getInputStream()) {
                for (int got = in.read(chunk); got >= 0; got = in.read(chunk)) {
                    if (bytes.size() + got > mostBytes)
                        throw new IOException("larger than " + mostBytes + " bytes");
                    bytes.write(chunk, 0, got);
                }
            }
            return bytes.toByteArray();
        } finally {
            connection.disconnect();
        }
    }

    // From the update's thread (port/ext/update_install_android.cpp): whether Android lets this app install its update.
    public boolean canInstallPackages() {
        return getPackageManager().canRequestPackageInstalls();
    }

    // Android's page for "Allow from this source", for this app.
    public void askToInstallPackages() {
        runOnUiThread(() -> {
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + getPackageName())));
            } catch (ActivityNotFoundException e) {
                Log.w("Verdite1", "no page for installing apps: " + e);
            }
        });
    }

    // From the update's thread: the file at an https URL into `path`, at most mostBytes. "" when it worked, else why.
    public String downloadToFile(String url, String path, long mostBytes) {
        String why = "";
        for (int attempt = 1; attempt <= DOWNLOAD_TRIES; attempt++) {
            try {
                fetchTo(url, new File(path), mostBytes);
                return "";
            } catch (IOException e) {
                Log.w("Verdite1", "update download, try " + attempt + ": " + e);
                why = e.getMessage() != null ? e.getMessage() : e.toString();
            }
        }
        new File(path).delete();
        return why;
    }

    private static void fetchTo(String url, File file, long mostBytes) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(url).openConnection();
        try {
            connection.setConnectTimeout(CONNECT_TIMEOUT_MS);
            connection.setReadTimeout(READ_TIMEOUT_MS);
            int status = connection.getResponseCode();
            if (status != HttpURLConnection.HTTP_OK)
                throw new IOException("HTTP " + status);
            byte[] chunk = new byte[64 * 1024];
            long written = 0;
            try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(file)) {
                for (int got = in.read(chunk); got >= 0; got = in.read(chunk)) {
                    written += got;
                    if (written > mostBytes)
                        throw new IOException("larger than " + mostBytes + " bytes");
                    out.write(chunk, 0, got);
                }
            }
        } finally {
            connection.disconnect();
        }
    }

    // From the update's thread: the checked APK at `path` handed to Android's installer, which asks the player
    // (UpdateStatusReceiver) and replaces the app. The file is removed. "" when it was handed over, else why.
    public String installPackage(String path) {
        File apk = new File(path);
        PackageInstaller installer = getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams params =
                new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        params.setAppPackageName(getPackageName());
        // (no question when Android allows it: once this app has installed itself, from Android 12)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S)
            params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
        int id = -1;
        try {
            id = installer.createSession(params);
            try (PackageInstaller.Session session = installer.openSession(id)) {
                try (InputStream in = new FileInputStream(apk);
                     OutputStream out = session.openWrite("update.apk", 0, apk.length())) {
                    byte[] chunk = new byte[64 * 1024];
                    for (int got = in.read(chunk); got >= 0; got = in.read(chunk))
                        out.write(chunk, 0, got);
                    session.fsync(out);
                }
                int flags = PendingIntent.FLAG_UPDATE_CURRENT
                        | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ? PendingIntent.FLAG_MUTABLE : 0);
                PendingIntent status = PendingIntent.getBroadcast(this, id, new Intent(this, UpdateStatusReceiver.class), flags);
                session.commit(status.getIntentSender());
            }
            return "";
        } catch (IOException | RuntimeException e) {
            Log.w("Verdite1", "update install: " + e);
            if (id >= 0)
                installer.abandonSession(id);
            return "Android's installer did not take the update: " + e.getMessage();
        } finally {
            apk.delete();
        }
    }

    private static String[] words(String text) {
        if (text == null || text.trim().isEmpty())
            return new String[0];
        return text.trim().split("\\s+");
    }
}
