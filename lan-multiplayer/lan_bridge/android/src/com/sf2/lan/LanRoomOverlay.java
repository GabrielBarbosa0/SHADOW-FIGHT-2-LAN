package com.sf2.lan;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Application;
import android.app.Dialog;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorFilter;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputFilter;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageButton;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.util.Locale;
import java.util.Properties;
import java.util.concurrent.atomic.AtomicBoolean;

/** Android implementation of the approved Labs/LAN-UI-Lab lobby. */
final class LanRoomOverlay {
    private static final float UI_SCALE = .80f;
    private static final AtomicBoolean STARTED = new AtomicBoolean();
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static final String BUTTON_TAG = "sf2-lan-room-button";

    private static final int INK = Color.rgb(47, 37, 27);
    private static final int BROWN = Color.rgb(103, 62, 36);
    private static final int BROWN_DARK = Color.rgb(52, 40, 28);
    private static final int PARCHMENT = Color.rgb(187, 149, 100);
    private static final int PARCHMENT_PANEL = Color.rgb(182, 140, 89);
    private static final int INNER_OUTLINE = Color.rgb(231, 201, 143);
    private static final int TITLE = Color.rgb(248, 248, 128);
    private static final int TITLE_MUTED = Color.rgb(207, 172, 117);
    private static final int FIELD = Color.rgb(243, 228, 189);
    private static final int CARD_IDLE = Color.rgb(215, 183, 125);
    private static final int CARD_ONLINE = Color.rgb(215, 199, 133);
    private static final int GREEN = Color.rgb(105, 145, 60);
    private static final int EXIT_TOP = Color.rgb(168, 86, 53);
    private static final int EXIT_BOTTOM = Color.rgb(114, 48, 31);

    private static volatile Typeface lobbyTypeface;

    static void start(Context context) {
        if (!(context instanceof Application) || !STARTED.compareAndSet(false, true)) return;
        ((Application) context).registerActivityLifecycleCallbacks(
            new Application.ActivityLifecycleCallbacks() {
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

    private static int dp(Context context, float value) {
        return Math.round(value * UI_SCALE
            * context.getResources().getDisplayMetrics().density);
    }

    private static Typeface typeface(Context context) {
        Typeface result = lobbyTypeface;
        if (result != null) return result;
        try {
            result = Typeface.createFromAsset(
                context.getAssets(), "sf2lan/fonts/sakkal-majalla-bold.ttf");
        } catch (RuntimeException ignored) {
            result = Typeface.DEFAULT_BOLD;
        }
        lobbyTypeface = result;
        return result;
    }

    private static GradientDrawable panel(Context context, int color, int stroke, float radius) {
        GradientDrawable result = new GradientDrawable();
        result.setColor(color);
        result.setStroke(Math.max(2, dp(context, 1.5f)), stroke);
        result.setCornerRadius(dp(context, radius));
        return result;
    }

    private static Drawable doubleOutline(Context context, float radius) {
        return new DoubleOutlineDrawable(
            BROWN_DARK,
            INNER_OUTLINE,
            Math.max(3, dp(context, 2f)),
            Math.max(2, dp(context, 1.5f)),
            dp(context, radius));
    }

    private static GradientDrawable circle(Context context, int top, int bottom, int stroke) {
        GradientDrawable result = new GradientDrawable(
            GradientDrawable.Orientation.TL_BR, new int[] { top, bottom });
        result.setShape(GradientDrawable.OVAL);
        result.setStroke(Math.max(2, dp(context, 1.5f)), stroke);
        return result;
    }

    private static TextView text(Context context, String value, float size, int color) {
        TextView result = new TextView(context);
        result.setText(value);
        result.setTextSize(size * UI_SCALE);
        result.setTextColor(color);
        result.setTypeface(typeface(context));
        result.setGravity(Gravity.CENTER_VERTICAL);
        result.setIncludeFontPadding(false);
        return result;
    }

    private static void attach(Activity activity) {
        ViewGroup root = activity.findViewById(android.R.id.content);
        if (root == null || root.findViewWithTag(BUTTON_TAG) != null) return;

        ImageButton trigger = new ImageButton(activity);
        trigger.setTag(BUTTON_TAG);
        trigger.setContentDescription("Abrir menu LAN");
        trigger.setImageDrawable(new LineIconDrawable(LineIconDrawable.NETWORK, BROWN_DARK));
        trigger.setScaleType(ImageView.ScaleType.CENTER_INSIDE);
        trigger.setPadding(dp(activity, 10), dp(activity, 10), dp(activity, 10), dp(activity, 10));
        trigger.setBackground(circle(activity, Color.rgb(214, 182, 120),
            Color.rgb(140, 96, 56), BROWN_DARK));
        FrameLayout.LayoutParams layout = new FrameLayout.LayoutParams(
            dp(activity, 44), dp(activity, 44), Gravity.TOP | Gravity.RIGHT);
        layout.topMargin = dp(activity, 42);
        layout.rightMargin = dp(activity, 12);
        root.addView(trigger, layout);
        trigger.setOnClickListener(view -> show(activity, trigger));
    }

    private static void show(Activity activity, View trigger) {
        if (activity.isFinishing()) return;
        trigger.setVisibility(View.INVISIBLE);

        Dialog dialog = new Dialog(activity);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setCancelable(true);
        dialog.setCanceledOnTouchOutside(true);

        LinearLayout card = new LinearLayout(activity);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(panel(activity, PARCHMENT, BROWN_DARK, 4));
        card.setForeground(doubleOutline(activity, 4));

        LinearLayout header = new LinearLayout(activity);
        header.setGravity(Gravity.CENTER_VERTICAL);
        header.setPadding(dp(activity, 14), dp(activity, 9), dp(activity, 10), dp(activity, 9));
        header.setBackgroundColor(BROWN);
        card.addView(header, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 70)));

        ImageView titleIcon = new ImageView(activity);
        titleIcon.setImageDrawable(new LineIconDrawable(LineIconDrawable.NETWORK, TITLE));
        titleIcon.setPadding(dp(activity, 9), dp(activity, 9), dp(activity, 9), dp(activity, 9));
        titleIcon.setBackground(circle(activity, BROWN_DARK, BROWN_DARK, Color.rgb(232, 214, 140)));
        header.addView(titleIcon, new LinearLayout.LayoutParams(dp(activity, 42), dp(activity, 42)));

        LinearLayout titleColumn = new LinearLayout(activity);
        titleColumn.setOrientation(LinearLayout.VERTICAL);
        titleColumn.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams titleParams = new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        titleParams.setMargins(dp(activity, 12), 0, dp(activity, 8), 0);
        header.addView(titleColumn, titleParams);
        TextView eyebrow = text(activity, "DUELO LOCAL", 10, TITLE_MUTED);
        eyebrow.setLetterSpacing(.12f);
        titleColumn.addView(eyebrow, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        titleColumn.addView(text(activity, "SHADOW FIGHT 2 LAN", 26, TITLE),
            new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));

        ImageButton close = new ImageButton(activity);
        close.setContentDescription("Fechar menu");
        close.setImageDrawable(new LineIconDrawable(LineIconDrawable.CLOSE, TITLE));
        close.setPadding(dp(activity, 9), dp(activity, 9), dp(activity, 9), dp(activity, 9));
        close.setBackground(circle(activity, BROWN_DARK, BROWN_DARK, Color.rgb(179, 141, 96)));
        header.addView(close, new LinearLayout.LayoutParams(dp(activity, 38), dp(activity, 38)));

        View headerDivider = new View(activity);
        headerDivider.setBackgroundColor(BROWN_DARK);
        card.addView(headerDivider, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, Math.max(2, dp(activity, 1.5f))));

        LinearLayout body = new LinearLayout(activity);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(activity, 16), dp(activity, 13), dp(activity, 16), dp(activity, 15));
        card.addView(body, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        android.content.SharedPreferences prefs = activity.getSharedPreferences(
            "sf2lan-lobby", Context.MODE_PRIVATE);
        LinearLayout fields = new LinearLayout(activity);
        fields.setOrientation(LinearLayout.HORIZONTAL);
        body.addView(fields, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        EditText host = addField(activity, fields, "ENDEREÇO DO RELAY",
            LineIconDrawable.ROUTER, "IP do computador", prefs.getString("host", ""), 1.45f);
        EditText code = addField(activity, fields, "CÓDIGO DA SALA",
            LineIconDrawable.KEY, "SF2L", normalizedCode(prefs.getString("code", "SF2L")), 1f);
        EditText port = addField(activity, fields, "PORTA",
            LineIconDrawable.RADIO, "24190", prefs.getString("port", "24190"), .55f);
        host.setInputType(InputType.TYPE_CLASS_PHONE);
        port.setInputType(InputType.TYPE_CLASS_NUMBER);
        port.setFilters(new InputFilter[] { new InputFilter.LengthFilter(5) });
        code.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS);
        code.setFilters(new InputFilter[] { new InputFilter.LengthFilter(4) });
        code.setLetterSpacing(.15f);
        code.addTextChangedListener(new TextWatcher() {
            private boolean changing;
            public void beforeTextChanged(CharSequence s, int start, int count, int after) { }
            public void onTextChanged(CharSequence s, int start, int before, int count) { }
            public void afterTextChanged(Editable editable) {
                if (changing) return;
                String normalized = editable.toString().toUpperCase(Locale.ROOT)
                    .replaceAll("[^A-Z0-9]", "");
                if (!normalized.equals(editable.toString())) {
                    changing = true;
                    editable.replace(0, editable.length(), normalized);
                    changing = false;
                }
            }
        });

        LinearLayout session = new LinearLayout(activity);
        session.setOrientation(LinearLayout.VERTICAL);
        session.setPadding(dp(activity, 10), dp(activity, 8), dp(activity, 10), dp(activity, 9));
        session.setBackground(panel(activity, PARCHMENT_PANEL, Color.rgb(140, 102, 63), 3));
        LinearLayout.LayoutParams sessionParams = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sessionParams.setMargins(0, dp(activity, 11), 0, dp(activity, 9));
        body.addView(session, sessionParams);

        LinearLayout sessionHeading = new LinearLayout(activity);
        sessionHeading.setGravity(Gravity.CENTER_VERTICAL);
        session.addView(sessionHeading, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 25)));
        TextView dot = text(activity, "●", 15, Color.rgb(129, 115, 99));
        sessionHeading.addView(dot, new LinearLayout.LayoutParams(dp(activity, 18),
            ViewGroup.LayoutParams.MATCH_PARENT));
        TextView state = text(activity, "FORA DA SALA", 15, Color.rgb(76, 52, 35));
        sessionHeading.addView(state, new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.MATCH_PARENT, 1f));
        TextView status = text(activity, "Configure o relay e entre na sala.", 12,
            Color.rgb(113, 81, 57));
        status.setGravity(Gravity.CENTER_VERTICAL | Gravity.RIGHT);
        sessionHeading.addView(status, new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.MATCH_PARENT, 1.5f));

        LinearLayout players = new LinearLayout(activity);
        players.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams playersParams = new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 58));
        playersParams.topMargin = dp(activity, 5);
        session.addView(players, playersParams);
        PlayerCard p1 = addPlayerCard(activity, players, "JOGADOR 1", "P1 · HOST");
        ImageView link = new ImageView(activity);
        link.setImageDrawable(new LineIconDrawable(LineIconDrawable.CABLE, BROWN));
        link.setPadding(dp(activity, 5), dp(activity, 17), dp(activity, 5), dp(activity, 17));
        players.addView(link, new LinearLayout.LayoutParams(dp(activity, 32),
            ViewGroup.LayoutParams.MATCH_PARENT));
        PlayerCard p2 = addPlayerCard(activity, players, "JOGADOR 2", "P2 · CONVIDADO");

        LinearLayout actions = new LinearLayout(activity);
        actions.setGravity(Gravity.CENTER);
        body.addView(actions, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 54)));
        Button join = addAction(activity, actions, "ENTRAR NA SALA", HexButtonDrawable.LIGHT);
        Button startFight = addAction(activity, actions, "INICIAR LUTA", HexButtonDrawable.GOLD);
        Button leave = addAction(activity, actions, "SAIR DA SALA", HexButtonDrawable.RED);

        TextView warning = text(activity, "", 12, Color.rgb(112, 36, 24));
        warning.setGravity(Gravity.CENTER);
        warning.setVisibility(View.GONE);
        body.addView(warning, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        dialog.setContentView(card);
        close.setOnClickListener(view -> dialog.dismiss());
        AtomicBoolean busy = new AtomicBoolean();
        boolean openedDuringFight = LanNativeBridge.arenaPhase() >= 2;

        join.setOnClickListener(view -> {
            if (!busy.compareAndSet(false, true)) return;
            String ip = host.getText().toString().trim();
            String roomCode = code.getText().toString().trim().toUpperCase(Locale.ROOT);
            String portText = port.getText().toString().trim();
            int portNumber;
            try { portNumber = Integer.parseInt(portText); }
            catch (NumberFormatException error) { portNumber = 0; }
            if (!ip.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}")
                || !roomCode.matches("[A-Z0-9]{4}")
                || portNumber < 1 || portNumber > 65535) {
                warning.setText("Confira o IPv4 do relay, o código de 4 letras/números e a porta UDP.");
                warning.setVisibility(View.VISIBLE);
                busy.set(false);
                return;
            }
            Properties properties = new Properties();
            properties.setProperty("mode", "client");
            properties.setProperty("peer", ip);
            properties.setProperty("token", roomCode);
            properties.setProperty("port", Integer.toString(portNumber));
            properties.setProperty("nativeControls", "true");
            prefs.edit().putString("host", ip).putString("code", roomCode)
                .putString("port", Integer.toString(portNumber)).apply();
            warning.setVisibility(View.GONE);
            new Thread(() -> {
                try {
                    LanTransport.openRoom(activity.getApplicationContext(), properties);
                } catch (Exception error) {
                    MAIN.post(() -> {
                        warning.setText("Não foi possível entrar na sala: " + error.getMessage());
                        warning.setVisibility(View.VISIBLE);
                    });
                } finally {
                    busy.set(false);
                }
            }, "sf2-lan-room-open").start();
        });

        startFight.setOnClickListener(view -> {
            if (LanTransport.requestFightStart()) {
                warning.setVisibility(View.GONE);
            } else {
                warning.setText(LanTransport.startFightHint());
                warning.setVisibility(View.VISIBLE);
            }
        });
        leave.setOnClickListener(view -> new AlertDialog.Builder(activity)
            .setMessage("Desconectar da sala LAN?")
            .setPositiveButton("DESCONECTAR", (d, which) -> LanTransport.leaveRoom())
            .setNegativeButton("CANCELAR", null).show());

        Runnable refresh = new Runnable() {
            public void run() {
                if (!dialog.isShowing() || activity.isFinishing()) return;
                int arenaPhase = LanNativeBridge.arenaPhase();
                if (!openedDuringFight && (arenaPhase == 2 || arenaPhase == 3)) {
                    dialog.dismiss();
                    return;
                }
                boolean active = LanTransport.hasRoom();
                boolean ready = LanTransport.isRoomReady();
                int role = LanTransport.playerRole();
                boolean fight = arenaPhase >= 1;
                state.setText(!active ? "FORA DA SALA"
                    : fight ? "LUTA EM ANDAMENTO"
                    : ready ? "CONEXÃO PRONTA" : "CONECTADO AO RELAY");
                status.setText(active ? LanTransport.roomStatus()
                    : "Configure o relay e entre na sala.");
                dot.setTextColor(active ? GREEN : Color.rgb(129, 115, 99));
                updatePlayer(activity, p1, active && (role == 1 || role == 2));
                updatePlayer(activity, p2, active && (ready || role == 2));

                boolean editable = !active && !fight && !busy.get();
                host.setEnabled(editable);
                code.setEnabled(editable);
                port.setEnabled(editable);
                setEnabled(join, editable);
                setEnabled(startFight, !fight && LanTransport.canStartFight());
                setEnabled(leave, active && !fight);
                MAIN.postDelayed(this, 350);
            }
        };

        dialog.setOnDismissListener(d -> {
            MAIN.removeCallbacks(refresh);
            if (!activity.isFinishing()) trigger.setVisibility(View.VISIBLE);
        });
        dialog.show();
        Window window = dialog.getWindow();
        if (window != null) {
            window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            window.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            WindowManager.LayoutParams params = window.getAttributes();
            params.dimAmount = .62f;
            int screenWidth = activity.getResources().getDisplayMetrics().widthPixels;
            params.width = Math.min(Math.round(screenWidth * .82f), dp(activity, 720));
            params.height = WindowManager.LayoutParams.WRAP_CONTENT;
            params.gravity = Gravity.CENTER;
            window.setAttributes(params);
        }
        MAIN.post(refresh);
    }

    private static EditText addField(Activity activity, LinearLayout row, String label,
        int icon, String hint, String value, float weight) {
        LinearLayout column = new LinearLayout(activity);
        column.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams columnParams = new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.WRAP_CONTENT, weight);
        columnParams.setMargins(dp(activity, 3), 0, dp(activity, 3), 0);
        row.addView(column, columnParams);
        TextView title = text(activity, label, 10, Color.rgb(93, 59, 37));
        Drawable drawable = new LineIconDrawable(icon, Color.rgb(93, 59, 37));
        drawable.setBounds(0, 0, dp(activity, 13), dp(activity, 13));
        title.setCompoundDrawables(drawable, null, null, null);
        title.setCompoundDrawablePadding(dp(activity, 5));
        column.addView(title, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 19)));
        EditText field = new EditText(activity);
        field.setSingleLine(true);
        field.setHint(hint);
        field.setText(value);
        field.setTextSize(16 * UI_SCALE);
        field.setTextColor(INK);
        field.setHintTextColor(Color.rgb(108, 90, 70));
        field.setTypeface(typeface(activity));
        field.setPadding(dp(activity, 8), 0, dp(activity, 8), 0);
        field.setBackground(panel(activity, FIELD, Color.rgb(118, 85, 58), 3));
        column.addView(field, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, dp(activity, 37)));
        return field;
    }

    private static PlayerCard addPlayerCard(Activity activity, LinearLayout row,
        String caption, String name) {
        LinearLayout card = new LinearLayout(activity);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setPadding(dp(activity, 7), dp(activity, 5), dp(activity, 6), dp(activity, 5));
        row.addView(card, new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.MATCH_PARENT, 1f));
        ImageView person = new ImageView(activity);
        person.setImageDrawable(new LineIconDrawable(LineIconDrawable.PERSON, Color.rgb(240, 214, 154)));
        person.setPadding(dp(activity, 7), dp(activity, 7), dp(activity, 7), dp(activity, 7));
        person.setBackground(circle(activity, Color.rgb(108, 74, 53),
            Color.rgb(108, 74, 53), Color.TRANSPARENT));
        card.addView(person, new LinearLayout.LayoutParams(dp(activity, 32), dp(activity, 32)));
        LinearLayout labels = new LinearLayout(activity);
        labels.setOrientation(LinearLayout.VERTICAL);
        labels.setGravity(Gravity.CENTER_VERTICAL);
        labels.setPadding(dp(activity, 7), 0, 0, 0);
        card.addView(labels, new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.MATCH_PARENT, 1f));
        labels.addView(text(activity, caption, 9, Color.rgb(130, 98, 66)),
            new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        labels.addView(text(activity, name, 14, Color.rgb(73, 53, 37)),
            new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        TextView status = text(activity, "Offline", 11, Color.rgb(116, 93, 70));
        labels.addView(status, new LinearLayout.LayoutParams(
            ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        ImageView state = new ImageView(activity);
        state.setPadding(dp(activity, 4), dp(activity, 4), dp(activity, 4), dp(activity, 4));
        card.addView(state, new LinearLayout.LayoutParams(dp(activity, 23), dp(activity, 23)));
        PlayerCard result = new PlayerCard();
        result.root = card;
        result.status = status;
        result.state = state;
        updatePlayer(activity, result, false);
        return result;
    }

    private static void updatePlayer(Activity activity, PlayerCard card, boolean connected) {
        card.root.setBackground(panel(activity, connected ? CARD_ONLINE : CARD_IDLE,
            connected ? Color.rgb(82, 110, 50) : Color.rgb(140, 102, 67), 3));
        card.status.setText(connected ? "Conectado" : "Offline");
        card.state.setImageDrawable(new LineIconDrawable(
            connected ? LineIconDrawable.CHECK : LineIconDrawable.DASH,
            connected ? GREEN : Color.rgb(128, 107, 87)));
    }

    private static Button addAction(Activity activity, LinearLayout row, String text, int style) {
        Button button = new Button(activity);
        button.setText(text);
        button.setTextSize(15 * UI_SCALE);
        int enabledColor = style == HexButtonDrawable.RED ? Color.rgb(255, 244, 201) : INK;
        int disabledColor = style == HexButtonDrawable.RED
            ? Color.rgb(224, 205, 172) : Color.rgb(113, 91, 65);
        button.setTextColor(new ColorStateList(
            new int[][] { new int[] { -android.R.attr.state_enabled }, new int[] {} },
            new int[] { disabledColor, enabledColor }));
        button.setTypeface(typeface(activity));
        button.setGravity(Gravity.CENTER);
        button.setPadding(dp(activity, 8), 0, dp(activity, 8), 0);
        button.setMinHeight(0);
        button.setMinWidth(0);
        button.setBackground(new HexButtonDrawable(style));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0,
            ViewGroup.LayoutParams.MATCH_PARENT, 1f);
        params.setMargins(dp(activity, 3), 0, dp(activity, 3), 0);
        row.addView(button, params);
        return button;
    }

    private static void setEnabled(Button button, boolean enabled) {
        button.setEnabled(enabled);
        Drawable background = button.getBackground();
        if (background instanceof HexButtonDrawable) {
            ((HexButtonDrawable) background).setEnabledVisual(enabled);
        }
    }

    private static String normalizedCode(String value) {
        String normalized = value == null ? "" : value.toUpperCase(Locale.ROOT)
            .replaceAll("[^A-Z0-9]", "");
        return normalized.length() == 4 ? normalized : "SF2L";
    }

    private static final class PlayerCard {
        LinearLayout root;
        TextView status;
        ImageView state;
    }

    /** Small Canvas vectors matching the Lucide shapes used by the HTML lab. */
    /** Mirrors the lab card's dark border plus its pale inset outline. */
    private static final class DoubleOutlineDrawable extends Drawable {
        private final Paint outerPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint innerPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final float outerWidth;
        private final float innerWidth;
        private final float radius;

        DoubleOutlineDrawable(int outerColor, int innerColor, float outerWidth,
                              float innerWidth, float radius) {
            this.outerWidth = outerWidth;
            this.innerWidth = innerWidth;
            this.radius = radius;
            outerPaint.setStyle(Paint.Style.STROKE);
            outerPaint.setStrokeWidth(outerWidth);
            outerPaint.setColor(outerColor);
            innerPaint.setStyle(Paint.Style.STROKE);
            innerPaint.setStrokeWidth(innerWidth);
            innerPaint.setColor(innerColor);
        }

        @Override public void draw(Canvas canvas) {
            Rect bounds = getBounds();
            float outerInset = outerWidth / 2f;
            RectF outer = new RectF(bounds.left + outerInset, bounds.top + outerInset,
                bounds.right - outerInset, bounds.bottom - outerInset);
            canvas.drawRoundRect(outer, radius, radius, outerPaint);

            float innerInset = outerWidth + innerWidth / 2f;
            RectF inner = new RectF(bounds.left + innerInset, bounds.top + innerInset,
                bounds.right - innerInset, bounds.bottom - innerInset);
            float innerRadius = Math.max(0f, radius - outerWidth);
            canvas.drawRoundRect(inner, innerRadius, innerRadius, innerPaint);
        }

        @Override public void setAlpha(int alpha) {
            outerPaint.setAlpha(alpha);
            innerPaint.setAlpha(alpha);
            invalidateSelf();
        }

        @Override public void setColorFilter(ColorFilter colorFilter) {
            outerPaint.setColorFilter(colorFilter);
            innerPaint.setColorFilter(colorFilter);
            invalidateSelf();
        }

        @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    private static final class LineIconDrawable extends Drawable {
        static final int NETWORK = 1, CLOSE = 2, ROUTER = 3, KEY = 4, RADIO = 5;
        static final int PERSON = 6, CABLE = 7, CHECK = 8, DASH = 9;
        private final int kind;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

        LineIconDrawable(int kind, int color) {
            this.kind = kind;
            paint.setColor(color);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeCap(Paint.Cap.ROUND);
            paint.setStrokeJoin(Paint.Join.ROUND);
        }

        public void draw(Canvas canvas) {
            Rect bounds = getBounds();
            float scale = Math.min(bounds.width(), bounds.height()) / 24f;
            float offsetX = bounds.left + (bounds.width() - 24f * scale) / 2f;
            float offsetY = bounds.top + (bounds.height() - 24f * scale) / 2f;
            canvas.save();
            canvas.translate(offsetX, offsetY);
            canvas.scale(scale, scale);
            paint.setStrokeWidth(2f);
            paint.setStyle(Paint.Style.STROKE);
            if (kind == NETWORK) {
                canvas.drawRoundRect(new RectF(16, 16, 22, 22), 1, 1, paint);
                canvas.drawRoundRect(new RectF(2, 16, 8, 22), 1, 1, paint);
                canvas.drawRoundRect(new RectF(9, 2, 15, 8), 1, 1, paint);
                svg(canvas, "M5 16v-3a1 1 0 0 1 1-1h12a1 1 0 0 1 1 1v3");
                svg(canvas, "M12 12V8");
            } else if (kind == CLOSE) {
                svg(canvas, "M18 6 6 18");
                svg(canvas, "m6 6 12 12");
            } else if (kind == ROUTER) {
                canvas.drawRoundRect(new RectF(2, 14, 22, 22), 2, 2, paint);
                svg(canvas, "M6.01 18H6"); svg(canvas, "M10.01 18H10");
                svg(canvas, "M15 10v4");
                svg(canvas, "M17.84 7.17a4 4 0 0 0-5.66 0");
                svg(canvas, "M20.66 4.34a8 8 0 0 0-11.31 0");
            } else if (kind == KEY) {
                svg(canvas, "M2.586 17.414A2 2 0 0 0 2 18.828V21a1 1 0 0 0 1 1h3a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h1a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h.172a2 2 0 0 0 1.414-.586l.814-.814a6.5 6.5 0 1 0-4-4z");
                Paint.Style old = paint.getStyle();
                paint.setStyle(Paint.Style.FILL);
                canvas.drawCircle(16.5f, 7.5f, .5f, paint);
                paint.setStyle(old);
            } else if (kind == RADIO) {
                svg(canvas, "M4.9 16.1C1 12.2 1 5.8 4.9 1.9");
                svg(canvas, "M7.8 4.7a6.14 6.14 0 0 0-.8 7.5");
                canvas.drawCircle(12, 9, 2, paint);
                svg(canvas, "M16.2 4.8c2 2 2.26 5.11.8 7.47");
                svg(canvas, "M19.1 1.9a9.96 9.96 0 0 1 0 14.1");
                svg(canvas, "M9.5 18h5"); svg(canvas, "m8 22 4-11 4 11");
            } else if (kind == PERSON) {
                canvas.drawCircle(12, 8, 5, paint);
                svg(canvas, "M20 21a8 8 0 0 0-16 0");
            } else if (kind == CABLE) {
                svg(canvas, "M17 19a1 1 0 0 1-1-1v-2a2 2 0 0 1 2-2h2a2 2 0 0 1 2 2v2a1 1 0 0 1-1 1z");
                svg(canvas, "M17 21v-2");
                svg(canvas, "M19 14V6.5a1 1 0 0 0-7 0v11a1 1 0 0 1-7 0V10");
                svg(canvas, "M21 21v-2"); svg(canvas, "M3 5V3");
                svg(canvas, "M4 10a2 2 0 0 1-2-2V6a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2a2 2 0 0 1-2 2z");
                svg(canvas, "M7 5V3");
            } else if (kind == CHECK) {
                canvas.drawCircle(12, 12, 10, paint);
                svg(canvas, "m16 9-5.5 5.5L8 12");
            } else {
                svg(canvas, "M10.1 2.182a10 10 0 0 1 3.8 0");
                svg(canvas, "M13.9 21.818a10 10 0 0 1-3.8 0");
                svg(canvas, "M17.609 3.721a10 10 0 0 1 2.69 2.7");
                svg(canvas, "M2.182 13.9a10 10 0 0 1 0-3.8");
                svg(canvas, "M20.279 17.609a10 10 0 0 1-2.7 2.69");
                svg(canvas, "M21.818 10.1a10 10 0 0 1 0 3.8");
                svg(canvas, "M3.721 6.391a10 10 0 0 1 2.7-2.69");
                svg(canvas, "M6.391 20.279a10 10 0 0 1-2.69-2.7");
            }
            canvas.restore();
        }

        private void svg(Canvas canvas, String pathData) {
            try {
                Path path = MiniSvgPathParser.createPath(pathData);
                canvas.drawPath(path, paint);
            } catch (RuntimeException error) {
                android.util.Log.e("SF2LAN", "Invalid lobby SVG path: " + pathData, error);
            }
        }
        public void setAlpha(int alpha) { paint.setAlpha(alpha); }
        public void setColorFilter(ColorFilter filter) { paint.setColorFilter(filter); }
        public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }

    private static final class HexButtonDrawable extends Drawable {
        static final int LIGHT = 0, GOLD = 1, RED = 2;
        private final int style;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private int alpha = 255;
        private boolean enabled = true;

        HexButtonDrawable(int style) { this.style = style; }

        public void draw(Canvas canvas) {
            Rect b = getBounds();
            float inset = Math.max(2f, b.height() * .055f);
            Path outer = hex(b.left, b.top, b.right, b.bottom);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(style == RED ? Color.rgb(61, 25, 18)
                : style == GOLD ? Color.rgb(97, 65, 22) : Color.rgb(64, 43, 30));
            paint.setAlpha(alpha);
            canvas.drawPath(outer, paint);
            Path inner = hex(b.left + inset, b.top + inset, b.right - inset, b.bottom - inset);
            int top = !enabled ? (style == RED ? Color.rgb(170, 120, 78)
                : Color.rgb(218, 199, 158)) : style == RED ? EXIT_TOP
                : style == GOLD ? Color.rgb(255, 248, 168) : Color.rgb(255, 251, 208);
            int bottom = !enabled ? (style == RED ? Color.rgb(135, 91, 61)
                : Color.rgb(181, 154, 111)) : style == RED ? EXIT_BOTTOM
                : style == GOLD ? Color.rgb(213, 163, 62) : Color.rgb(169, 133, 93);
            paint.setShader(new LinearGradient(0, b.top, 0, b.bottom,
                top, bottom, Shader.TileMode.CLAMP));
            canvas.drawPath(inner, paint);
            paint.setShader(null);
        }
        void setEnabledVisual(boolean value) {
            enabled = value;
            invalidateSelf();
        }

        private Path hex(float left, float top, float right, float bottom) {
            float cut = (right - left) * .08f;
            float middle = (top + bottom) / 2f;
            Path path = new Path();
            path.moveTo(left + cut, top); path.lineTo(right - cut, top);
            path.lineTo(right, middle); path.lineTo(right - cut, bottom);
            path.lineTo(left + cut, bottom); path.lineTo(left, middle); path.close();
            return path;
        }
        public void setAlpha(int value) { alpha = value; invalidateSelf(); }
        public void setColorFilter(ColorFilter filter) { paint.setColorFilter(filter); }
        public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    }
}
