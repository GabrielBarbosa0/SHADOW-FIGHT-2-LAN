package com.sf2.lan;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Application;
import android.content.Context;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.graphics.Color;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.net.Inet4Address;
import java.net.NetworkInterface;
import java.util.Collections;
import java.util.Properties;
import java.util.concurrent.atomic.AtomicBoolean;

/** Small native Android lobby; no replacement joystick and no save writes. */
final class LanRoomOverlay {
    private static final AtomicBoolean STARTED = new AtomicBoolean();
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final String BUTTON_TAG = "sf2-lan-room-button";

    static void start(Context context) {
        if (!(context instanceof Application) || !STARTED.compareAndSet(false, true)) return;
        ((Application) context).registerActivityLifecycleCallbacks(new Application.ActivityLifecycleCallbacks() {
            public void onActivityResumed(Activity activity) {
                if (activity.getClass().getName().contains("Unity")) attach(activity);
            }
            public void onActivityCreated(Activity a, Bundle b) { }
            public void onActivityStarted(Activity a) { }
            public void onActivityPaused(Activity a) { }
            public void onActivityStopped(Activity a) { }
            public void onActivitySaveInstanceState(Activity a, Bundle b) { }
            public void onActivityDestroyed(Activity a) { }
        });
    }

    private static int dp(Activity activity, int value) {
        return Math.round(value * activity.getResources().getDisplayMetrics().density);
    }

    private static void attach(Activity activity) {
        ViewGroup root = activity.findViewById(android.R.id.content);
        if (root == null || root.findViewWithTag(BUTTON_TAG) != null) return;
        Button button = new Button(activity);
        button.setTag(BUTTON_TAG);
        button.setText("LAN");
        button.setTextColor(Color.WHITE);
        button.setBackgroundTintList(android.content.res.ColorStateList.valueOf(Color.rgb(32, 72, 94)));
        FrameLayout.LayoutParams layout = new FrameLayout.LayoutParams(dp(activity, 76), dp(activity, 48), Gravity.TOP | Gravity.RIGHT);
        layout.topMargin = dp(activity, 42);
        layout.rightMargin = dp(activity, 12);
        root.addView(button, layout);
        button.setOnClickListener(view -> show(activity));
    }

    private static TextView label(Activity a, LinearLayout column, String text) {
        TextView label = new TextView(a);
        label.setText(text);
        label.setTextSize(15);
        label.setPadding(0, dp(a, 6), 0, dp(a, 6));
        column.addView(label);
        return label;
    }

    private static EditText field(Activity a, LinearLayout column, String hint, String value) {
        EditText field = new EditText(a);
        field.setSingleLine(true);
        field.setHint(hint);
        field.setText(value);
        column.addView(field);
        return field;
    }

    private static void show(Activity activity) {
        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(dp(activity, 20), dp(activity, 8), dp(activity, 20), dp(activity, 8));
        label(activity, column, "Sala LAN • 2 jogadores\nMesmo Wi-Fi. Shadow e Espada Ninja fixos.");
        TextView addresses = label(activity, column, "Consultando IP local...");
        new Thread(() -> {
            String value = localAddresses();
            MAIN.post(() -> addresses.setText("IP deste aparelho: " + value + " • UDP 24190"));
        }, "sf2-lan-addresses").start();
        android.content.SharedPreferences prefs = activity.getSharedPreferences("sf2lan-lobby", Context.MODE_PRIVATE);
        EditText host = field(activity, column, "IP de quem criou a sala", prefs.getString("host", ""));
        EditText code = field(activity, column, "Código da sala (igual nos dois aparelhos)", prefs.getString("code", ""));
        TextView status = label(activity, column, LanTransport.roomStatus());
        TextView warning = label(activity, column,
            "Prévia: conecta os jogadores, mas ainda não abre uma arena independente. " +
            "O bloqueio Completed não é contornado por estes botões. Saia da sala somente fora de uma luta.");
        Button create = new Button(activity); create.setText("CRIAR SALA"); column.addView(create);
        Button join = new Button(activity); join.setText("ENTRAR NA SALA"); column.addView(join);
        Button leave = new Button(activity); leave.setText("SAIR DA SALA"); column.addView(leave);
        ScrollView scroll = new ScrollView(activity); scroll.addView(column);
        AlertDialog dialog = new AlertDialog.Builder(activity).setTitle("Shadow Fight 2 • LAN")
            .setView(scroll).setNegativeButton("VOLTAR AO JOGO", null).create();
        AtomicBoolean busy = new AtomicBoolean();
        android.view.View.OnClickListener connect = view -> {
            if (!busy.compareAndSet(false, true)) return;
            String ip = host.getText().toString().trim();
            String roomCode = code.getText().toString().trim();
            if (roomCode.length() < 4 || roomCode.length() > 32 || !roomCode.matches("[A-Za-z0-9-]+")
                || (view == join && !ip.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}"))) {
                warning.setText("Use um código de 4–32 letras/números/hífens e, para entrar, o IPv4 do criador.");
                busy.set(false); return;
            }
            Properties properties = new Properties();
            properties.setProperty("mode", view == create ? "host" : "client");
            properties.setProperty("peer", ip);
            properties.setProperty("token", roomCode);
            properties.setProperty("port", "24190");
            properties.setProperty("nativeControls", "true");
            prefs.edit().putString("host", ip).putString("code", roomCode).apply();
            new Thread(() -> {
                try { LanTransport.openRoom(activity.getApplicationContext(), properties); }
                catch (Exception error) { MAIN.post(() -> warning.setText("Não foi possível abrir a sala: " + error.getMessage())); }
                finally { busy.set(false); }
            }, "sf2-lan-room-open").start();
        };
        create.setOnClickListener(connect); join.setOnClickListener(connect);
        leave.setOnClickListener(view -> new AlertDialog.Builder(activity)
            .setMessage("Desconectar da sala? Faça isso após sair da luta pelo jogo; abandonar uma luta ainda não está implementado.")
            .setPositiveButton("DESCONECTAR", (d, which) -> LanTransport.leaveRoom())
            .setNegativeButton("CANCELAR", null).show());
        Runnable refresh = new Runnable() {
            public void run() {
                if (!dialog.isShowing() || activity.isFinishing()) return;
                boolean active = LanTransport.hasRoom();
                status.setText(LanTransport.roomStatus());
                create.setEnabled(!active && !busy.get()); join.setEnabled(!active && !busy.get());
                leave.setEnabled(active); host.setEnabled(!active); code.setEnabled(!active);
                MAIN.postDelayed(this, 400);
            }
        };
        dialog.setOnDismissListener(d -> MAIN.removeCallbacks(refresh));
        dialog.show(); MAIN.post(refresh);
    }

    private static String localAddresses() {
        StringBuilder result = new StringBuilder();
        try {
            for (NetworkInterface nic : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!nic.isUp() || nic.isLoopback()) continue;
                for (java.net.InetAddress ip : Collections.list(nic.getInetAddresses())) {
                    if (!(ip instanceof Inet4Address) || ip.isLoopbackAddress()) continue;
                    if (result.length() > 0) result.append(" / ");
                    result.append(ip.getHostAddress());
                }
            }
        } catch (Exception ignored) { }
        return result.length() == 0 ? "indisponível; confira o Wi-Fi" : result.toString();
    }
}
