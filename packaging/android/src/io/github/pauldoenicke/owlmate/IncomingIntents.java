// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.pauldoenicke.owlmate;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;

/**
 * Passes on to C++ what an intent contains, and reads files of other apps. app/src/load/incoming_games.cpp decides what
 * happens with it. Any app can send any intent, so nothing here relies on its content.
 */
public final class IncomingIntents
{
    private static final String TAG = "OwlMate";

    private final Activity activity;
    private boolean started;
    private Intent waiting;

    IncomingIntents(Activity activity)
    {
        this.activity = activity;
    }

    /** Waits until C++ is ready. Until then, the last one counts. */
    synchronized void receive(Intent intent)
    {
        if (started)
            handOver(intent);
        else
            waiting = intent;
    }

    /** Called from C++ as soon as there is a window. */
    public synchronized void start()
    {
        started = true;
        if (waiting != null)
            handOver(waiting);
        waiting = null;
    }

    private static void handOver(Intent intent)
    {
        final String action = intent.getAction();
        final Uri file = Intent.ACTION_SEND.equals(action) ? sharedFile(intent) : intent.getData();
        intentReceived(action, file == null ? null : file.normalizeScheme().toString(),
            file == null ? null : file.getAuthority(), sharedText(intent));
    }

    private static Uri sharedFile(Intent intent)
    {
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
                return intent.getParcelableExtra(Intent.EXTRA_STREAM, Uri.class);
            final Object file = intent.getParcelableExtra(Intent.EXTRA_STREAM);
            return file instanceof Uri ? (Uri) file : null;
        } catch (RuntimeException e) { // Extras of an unknown class
            Log.w(TAG, "Unreadable file in an intent", e);
            return null;
        }
    }

    private static String sharedText(Intent intent)
    {
        try {
            final CharSequence text = intent.getCharSequenceExtra(Intent.EXTRA_TEXT);
            return text == null ? null : text.toString();
        } catch (RuntimeException e) {
            Log.w(TAG, "Unreadable text in an intent", e);
            return null;
        }
    }

    /**
     * Called from C++, which limits how many there are at the same time. The other app may only download the file now,
     * so it has a thread of its own. Always ends in fileRead(), otherwise the file would count forever.
     */
    public void read(int number, String address, int limit)
    {
        final Thread thread = new Thread(() -> {
            final Uri file = Uri.parse(address);
            final byte[] content = contentOf(file, limit);
            fileRead(number, content == null ? null : nameOf(file), content);
        }, "file of another app");
        try {
            thread.start();
        } catch (OutOfMemoryError e) {
            Log.w(TAG, "No thread for the file of another app", e);
            fileRead(number, null, null);
        }
    }

    private byte[] contentOf(Uri file, int limit)
    {
        try (InputStream input = activity.getContentResolver().openInputStream(file)) {
            if (input == null)
                return null;
            final ByteArrayOutputStream content = new ByteArrayOutputStream();
            final byte[] part = new byte[64 * 1024];
            while (content.size() < limit) {
                final int size = input.read(part, 0, Math.min(part.length, limit - content.size()));
                if (size < 0)
                    break;
                content.write(part, 0, size);
            }
            return content.toByteArray();
        } catch (IOException | RuntimeException | OutOfMemoryError e) { // The other app can throw anything.
            Log.w(TAG, "Cannot read the file of another app", e);
            return null;
        }
    }

    /** The name that people know. The address often only has a number. */
    private String nameOf(Uri file)
    {
        final String[] columns = {OpenableColumns.DISPLAY_NAME};
        try (Cursor cursor = activity.getContentResolver().query(file, columns, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && cursor.getColumnCount() > 0)
                return cursor.getString(0);
        } catch (RuntimeException | OutOfMemoryError e) {
            Log.w(TAG, "Cannot read the name of a file", e);
        }
        return null;
    }

    private static native void intentReceived(String action, String address, String authority, String text);
    private static native void fileRead(int number, String name, byte[] content);
}
