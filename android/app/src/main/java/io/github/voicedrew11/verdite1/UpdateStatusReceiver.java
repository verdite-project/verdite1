package io.github.voicedrew11.verdite1;

import android.content.ActivityNotFoundException;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInstaller;
import android.os.Build;
import android.util.Log;
import android.widget.Toast;

// Android's installer answering VerditeActivity.installPackage: it asks the player first, or says how it went. Not
// exported: only the installer's PendingIntent, sent as this app, reaches it.
public class UpdateStatusReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context context, Intent intent) {
        int status = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
        if (status == PackageInstaller.STATUS_PENDING_USER_ACTION) {
            askPlayer(context, intent);
            return;
        }
        // (on success Android has already stopped this app; a player who said no needs no message)
        if (status == PackageInstaller.STATUS_SUCCESS || status == PackageInstaller.STATUS_FAILURE_ABORTED)
            return;
        String message = intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE);
        Log.w("Verdite1", "update not installed: " + status + " " + message);
        Toast.makeText(context, "Verdite1 was not updated" + (message != null ? ": " + message : "."), Toast.LENGTH_LONG)
                .show();
    }

    // Android's own "Do you want to update this app?".
    private static void askPlayer(Context context, Intent intent) {
        Intent confirm = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                ? intent.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class)
                : intent.getParcelableExtra(Intent.EXTRA_INTENT);
        if (confirm == null)
            return;
        confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            context.startActivity(confirm);
        } catch (ActivityNotFoundException e) {
            Log.w("Verdite1", "no installer to ask the player: " + e);
        }
    }
}
