package com.sf2.lan;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Application;
import android.content.Context;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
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
    private static final int PARCHMENT_DARK = Color.rgb(108, 74, 53);
    private static final int PARCHMENT = Color.rgb(187, 149, 100);
    private static final int BORDER = Color.rgb(52, 40, 28);
    private static final int TITLE_YELLOW = Color.rgb(248, 248, 128);
    private static final int TITLE_BROWN = Color.rgb(103, 62, 36);
    private static final int EXIT_DARK = Color.rgb(138, 77, 46);
    private static final int EXIT_LIGHT = Color.rgb(188, 128, 74);
    private static final int BUTTON_LIGHT = Color.rgb(255, 255, 217);
    private static final int BUTTON_DARK = Color.rgb(198, 182, 158);
    private static final int BUTTON_TEXT = Color.rgb(47, 37, 27);
    private static volatile Typeface lobbyTypeface;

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

    private static Typeface typeface(Activity activity) {
        Typeface result = lobbyTypeface;
        if (result != null) return result;
        try {
            result = Typeface.createFromAsset(activity.getAssets(), "sf2lan/fonts/sakkal-majalla-bold.ttf");
        } catch (RuntimeException ignored) {
            result = Typeface.DEFAULT_BOLD;
        }
        lobbyTypeface = result;
        return result;
    }

    private static GradientDrawable background(Activity activity, int top, int bottom) {
        GradientDrawable drawable = new GradientDrawable(
            GradientDrawable.Orientation.TOP_BOTTOM, new int[] { top, bottom });
        drawable.setStroke(dp(activity, 2), BORDER);
        drawable.setCornerRadius(dp(activity, 2));
        return drawable;
    }

    private static void styleButton(Activity activity, Button button, boolean exit) {
        button.setTypeface(typeface(activity));
        button.setTextSize(19);
        button.setTextColor(exit ? BUTTON_LIGHT : BUTTON_TEXT);
        button.setBackground(background(activity,
            exit ? EXIT_LIGHT : BUTTON_LIGHT,
            exit ? EXIT_DARK : BUTTON_DARK));
    }

    private static LinearLayout buttonRow(Activity activity, LinearLayout column) {
        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setWeightSum(2.0f);
        column.addView(row, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return row;
    }

    private static Button rowButton(
        Activity activity,
        LinearLayout row,
        String text,
        boolean exit,
        boolean first
    ) {
        Button button = new Button(activity);
        button.setText(text);
        styleButton(activity, button, exit);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
            0, dp(activity, 50), 1.0f);
        params.setMargins(
            first ? 0 : dp(activity, 4),
            dp(activity, 4),
            first ? dp(activity, 4) : 0,
            dp(activity, 4));
        row.addView(button, params);
        return button;
    }

    private static void attach(Activity activity) {
        ViewGroup root = activity.findViewById(android.R.id.content);
        if (root == null || root.findViewWithTag(BUTTON_TAG) != null) return;
        Button button = new Button(activity);
        button.setTag(BUTTON_TAG);
        button.setText("LAN");
        button.setTypeface(typeface(activity));
        button.setTextSize(18);
        button.setTextColor(TITLE_YELLOW);
        button.setBackground(background(activity, PARCHMENT_DARK, TITLE_BROWN));
        FrameLayout.LayoutParams layout = new FrameLayout.LayoutParams(dp(activity, 76), dp(activity, 48), Gravity.TOP | Gravity.RIGHT);
        layout.topMargin = dp(activity, 42);
        layout.rightMargin = dp(activity, 12);
        root.addView(button, layout);
        button.setOnClickListener(view -> show(activity));
    }

    private static TextView label(Activity a, LinearLayout column, String text) {
        TextView label = new TextView(a);
        label.setText(text);
        label.setTextSize(19);
        label.setTextColor(BUTTON_TEXT);
        label.setTypeface(typeface(a));
        label.setPadding(0, dp(a, 6), 0, dp(a, 6));
        column.addView(label);
        return label;
    }

    private static EditText field(Activity a, LinearLayout column, String hint, String value) {
        EditText field = new EditText(a);
        field.setSingleLine(true);
        field.setHint(hint);
        field.setText(value);
        field.setTextSize(19);
        field.setTextColor(BUTTON_TEXT);
        field.setHintTextColor(PARCHMENT_DARK);
        field.setTypeface(typeface(a));
        field.setBackgroundTintList(android.content.res.ColorStateList.valueOf(BORDER));
        column.addView(field);
        return field;
    }

    private static void show(Activity activity) {
        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        column.setPadding(dp(activity, 20), dp(activity, 8), dp(activity, 20), dp(activity, 8));
        column.setBackgroundColor(PARCHMENT);
        TextView addresses = label(activity, column, "Consultando IP local...");
        new Thread(() -> {
            String value = localAddresses();
            MAIN.post(() -> addresses.setText("IP deste aparelho: " + value + " • UDP 24190"));
        }, "sf2-lan-addresses").start();
        android.content.SharedPreferences prefs = activity.getSharedPreferences("sf2lan-lobby", Context.MODE_PRIVATE);
        EditText host = field(activity, column, "IP de quem criou a sala", prefs.getString("host", ""));
        EditText code = field(activity, column, "Código da sala (igual nos dois aparelhos)", prefs.getString("code", ""));
        TextView status = label(activity, column, LanTransport.roomStatus());
        TextView warning = label(activity, column, "");
        warning.setVisibility(android.view.View.GONE);
        LinearLayout connectionRow = buttonRow(activity, column);
        Button create = rowButton(activity, connectionRow, "CRIAR SALA", false, true);
        Button join = rowButton(activity, connectionRow, "ENTRAR NA SALA", false, false);
        LinearLayout fightRow = buttonRow(activity, column);
        Button startFight = rowButton(activity, fightRow, "INICIAR LUTA", false, true);
        Button leave = rowButton(activity, fightRow, "SAIR DA SALA", true, false);
        ScrollView scroll = new ScrollView(activity); scroll.setBackgroundColor(PARCHMENT); scroll.addView(column);
        TextView title = new TextView(activity);
        title.setText("Shadow Fight 2 LAN");
        title.setTextSize(27);
        title.setTextColor(TITLE_YELLOW);
        title.setTypeface(typeface(activity));
        title.setGravity(Gravity.CENTER_VERTICAL);
        title.setPadding(dp(activity, 20), dp(activity, 10), dp(activity, 20), dp(activity, 8));
        title.setBackgroundColor(TITLE_BROWN);
        AlertDialog dialog = new AlertDialog.Builder(activity).setCustomTitle(title)
            .setView(scroll).create();
        AtomicBoolean busy = new AtomicBoolean();
        android.view.View.OnClickListener connect = view -> {
            if (!busy.compareAndSet(false, true)) return;
            String ip = host.getText().toString().trim();
            String roomCode = code.getText().toString().trim();
            if (roomCode.length() < 4 || roomCode.length() > 32 || !roomCode.matches("[A-Za-z0-9-]+")
                || (view == join && !ip.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}"))) {
                warning.setVisibility(android.view.View.VISIBLE);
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
                catch (Exception error) { MAIN.post(() -> {
                    warning.setVisibility(android.view.View.VISIBLE);
                    warning.setText("Não foi possível abrir a sala: " + error.getMessage());
                }); }
                finally { busy.set(false); }
            }, "sf2-lan-room-open").start();
        };
        create.setOnClickListener(connect); join.setOnClickListener(connect);
        startFight.setOnClickListener(view -> {
            if (LanTransport.requestFightStart()) {
                warning.setVisibility(android.view.View.GONE);
            } else {
                warning.setVisibility(android.view.View.VISIBLE);
                warning.setText(LanTransport.startFightHint());
            }
        });
        leave.setOnClickListener(view -> new AlertDialog.Builder(activity)
            .setMessage("Desconectar da sala? Faça isso após sair da luta pelo jogo; abandonar uma luta ainda não está implementado.")
            .setPositiveButton("DESCONECTAR", (d, which) -> LanTransport.leaveRoom())
            .setNegativeButton("CANCELAR", null).show());
        Runnable refresh = new Runnable() {
            public void run() {
                if (!dialog.isShowing() || activity.isFinishing()) return;
                int arenaPhase = LanNativeBridge.arenaPhase();
                if (arenaPhase == 2 || arenaPhase == 3) {
                    dialog.dismiss();
                    return;
                }
                boolean active = LanTransport.hasRoom();
                status.setText(LanTransport.roomStatus());
                create.setEnabled(!active && !busy.get()); join.setEnabled(!active && !busy.get());
                startFight.setEnabled(LanTransport.canStartFight());
                leave.setEnabled(active); host.setEnabled(!active); code.setEnabled(!active);
                create.setAlpha(create.isEnabled() ? 1f : 0.48f);
                join.setAlpha(join.isEnabled() ? 1f : 0.48f);
                startFight.setAlpha(startFight.isEnabled() ? 1f : 0.48f);
                leave.setAlpha(leave.isEnabled() ? 1f : 0.48f);
                MAIN.postDelayed(this, 400);
            }
        };
        dialog.setOnDismissListener(d -> MAIN.removeCallbacks(refresh));
        dialog.show();
        dialog.setCanceledOnTouchOutside(true);
        for (String dividerName : new String[] { "titleDivider", "titleDividerNoCustom" }) {
            int dividerId = activity.getResources().getIdentifier(dividerName, "id", "android");
            android.view.View divider = dividerId == 0 ? null : dialog.findViewById(dividerId);
            if (divider != null) divider.setBackgroundColor(BORDER);
        }
        MAIN.post(refresh);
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
