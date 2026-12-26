// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.pauldoenicke.owlmate;

import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.os.Bundle;

import org.qtproject.qt.android.bindings.QtActivity;

/** The activity of Qt. It also takes what other apps hand over with "Open with" and "Share". */
public class OwlMateActivity extends QtActivity
{
    private static final int SDK_WITH_LOCAL_NETWORK = 37;
    private static final String LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK";
    private static final int LOCAL_NETWORK_REQUEST = 0x4c4e; // Qt counts its own ones from 0.

    private final IncomingIntents incomingIntents = new IncomingIntents(this);

    @Override
    public void onCreate(Bundle savedInstanceState)
    {
        final Intent intent = getIntent();
        // Android keeps the intent and shows it again when it makes the activity anew, for example after it has closed
        // the app in the background, and when the user comes back with the list of recent apps.
        final boolean isNew = savedInstanceState == null
            && (intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) == 0;
        if (isNew)
            incomingIntents.receive(intent);
        if (!isStartForDevelopment(intent))
            setIntent(withoutContent());
        super.onCreate(savedInstanceState);
        // Otherwise Android lays a strip of its own color over the navigation of the app, behind its three buttons.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
            getWindow().setNavigationBarContrastEnforced(false);
    }

    @Override
    protected void onNewIntent(Intent intent)
    {
        incomingIntents.receive(intent);
        super.onNewIntent(withoutContent());
    }

    /** Called from C++ with the color of the window. */
    public void setBackground(int color)
    {
        runOnUiThread(() -> getWindow().setBackgroundDrawable(new ColorDrawable(color)));
    }

    /** Called from C++, before a room is opened. Android only asks if the user has not decided yet. */
    public void askForLocalNetwork()
    {
        if (Build.VERSION.SDK_INT < SDK_WITH_LOCAL_NETWORK)
            return;
        runOnUiThread(() -> {
            if (checkSelfPermission(LOCAL_NETWORK) != PackageManager.PERMISSION_GRANTED)
                requestPermissions(new String[] {LOCAL_NETWORK}, LOCAL_NETWORK_REQUEST);
        });
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults)
    {
        // Nobody waits for the answer. Qt would look for a request of its own.
        if (requestCode != LOCAL_NETWORK_REQUEST)
            super.onRequestPermissionsResult(requestCode, permissions, grantResults);
    }

    /** Called from C++. */
    public IncomingIntents incomingIntents()
    {
        return incomingIntents;
    }

    /** What Qt gets to see. It reads extras, and those of a stranger can crash it. */
    private Intent withoutContent()
    {
        return new Intent(Intent.ACTION_MAIN).setComponent(getComponentName());
    }

    /** Qt Creator passes options for debugging to Qt this way. */
    private boolean isStartForDevelopment(Intent intent)
    {
        return (getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0
            && Intent.ACTION_MAIN.equals(intent.getAction());
    }
}
