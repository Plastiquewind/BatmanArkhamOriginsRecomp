package com.arkhamoriginsrecomp.port;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.Surface;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;

import com.arkhamoriginsrecomp.port.launcher.Launch;
import port.app.FpsCounter;
import port.app.FpsOverlay;
import port.app.SystemInfo;
import port.app.TouchPad;

/** The game's activity: the launcher starts it with the chosen renderer and folders (Launch), it loads the native
 *  library (the lifted game and the Win32 host), hands it the surface and the userdata folder, and reports the
 *  game's state back to the launcher. The gamepad goes through GameInput, the touch screen through TouchPad (the
 *  on-screen pad in play, the mouse in the front end and the pause menu). */
public final class GameActivity extends Activity implements SurfaceHolder.Callback {
    /* The host's entry points (android-win32-d3d9-host, host/android_main.c); PORT_JNI in port_game.h must name
       this package and class. */
    static native void nativeSurface(Surface surface);
    static native int nativeConfigure(int fps, int queryWaitUs, int precacheWaitUs, boolean benchmark);
    static native int nativeStart(String userdata, String renderer, boolean fixedSeed, int renderWidth, int renderHeight, int executionMode);
    static native int nativeStatus();
    static native void nativePause(boolean paused);
    static native void nativeKey(int vk, boolean down);
    static native boolean nativeGamepad(boolean present, int buttons, int leftTrigger, int rightTrigger,
                                        int leftX, int leftY, int rightX, int rightY);
    static native boolean nativePointer(float x, float y, boolean relative);
    static native void nativeButton(boolean down);
    /** The player's situation from the game's objects (android/game/origins_objects.c): PORT_STATE_* bits, -1
     *  before the game can be read. */
    static native int nativeTouchPadState();
    /** The on-screen pad's XINPUT_GAMEPAD (TouchPad): merged into controller 0 while active. */
    static native boolean nativeTouchPad(boolean active, int buttons, int leftTrigger, int rightTrigger,
                                         int leftX, int leftY, int rightX, int rightY);
    /** The mouse wheel (WHEEL_DELTA 120 a notch, positive away from the user): menu swipes (TouchPad). */
    static native void nativeMouseWheel(int delta);
    static native long nativeFrameTimes(int[] intervalsUs);
    static native String nativeGpuStrings();
    /** The game's XInput rumble (XInputSetState): left motor in the high 16 bits, right in the low 16; 0 when the
     *  game set none in the last 250 ms. */
    static native int nativeRumble();

    private final Handler handler = new Handler();
    private final GameInput input = new GameInput();
    private Launch launch;
    private FrameLayout root;
    private TextView status;
    /* The loading splash over everything from Play until the first frame; null without one. */
    private android.widget.ImageView splash;
    private FpsOverlay fpsOverlay;
    private TouchPad touchPad;
    private boolean surfaceReady, started;
    private int displayWidth, displayHeight;

    /** The player's launcher choices ("option.crash_monitor", "language"), read from the launcher's file: the
     *  launcher runs in its own process, and Launch.attach() puts the options into this process's environment only
     *  after the crash monitor decision below has to be made. Empty when unreadable. */
    private java.util.Properties launcherChoices() {
        java.util.Properties choices = new java.util.Properties();
        try (java.io.FileInputStream in = new java.io.FileInputStream(new File(getFilesDir(), "launcher/choices.properties"))) {
            choices.load(in);
        } catch (IOException | IllegalArgumentException unreadable) {
            choices.clear();
        }
        return choices;
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        /* The crash monitor: GameWatchActivity, in a second process that stays for the whole game, starts the game
           and shows the reason after a crash. Off, the game starts here. */
        java.util.Properties choices = getIntent().getBooleanExtra("crash.watched", false) ? null : launcherChoices();
        String monitor = choices != null ? choices.getProperty("option.crash_monitor", "0") : "0";
        if ("1".equals(monitor) || "true".equals(monitor)) {
            Intent watch = new Intent(this, GameWatchActivity.class);
            if (getIntent().getExtras() != null) watch.putExtras(getIntent().getExtras());
            /* The launcher's language for the crash dialog (empty: the device's). */
            watch.putExtra("crash.language", choices.getProperty("language", ""));
            startActivity(watch);
            finish();
            return;
        }
        setResult(RESULT_OK);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        WindowManager.LayoutParams windowOptions = getWindow().getAttributes();
        windowOptions.preferredRefreshRate = displayRateFor(fpsLimit());
        getWindow().setAttributes(windowOptions);
        root = new FrameLayout(this);
        SurfaceView surface = new SurfaceView(this);
        surface.getHolder().addCallback(this);
        root.addView(surface, new FrameLayout.LayoutParams(-1, -1));
        status = new TextView(this);
        status.setTextColor(0xFFFFFFFF);
        status.setGravity(Gravity.CENTER);
        root.addView(status, new FrameLayout.LayoutParams(-1, -1));
        /* The game's title while it loads (game_splash, composed at build time from the installed game by
           tools/launcher_art.py); a build without the drawable shows only the label. */
        int splashImage = getResources().getIdentifier("game_splash", "drawable", getPackageName());
        if (splashImage != 0) {
            splash = new android.widget.ImageView(this);
            splash.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
            splash.setImageResource(splashImage);
            splash.setBackgroundColor(0xFF000000);
            root.addView(splash, new FrameLayout.LayoutParams(-1, -1));
            status.setVisibility(View.GONE);   /* the label stays for messages: errors, the game's exit code */
        }
        setContentView(root);
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);

        System.loadLibrary(PortConfig.LIBRARY);
        try {
            launch = Launch.attach(this);   /* before native code: PORT_* in the process environment */
        } catch (RuntimeException noLauncher) {
            android.util.Log.w(PortConfig.LOG_TAG, "launcher: " + noLauncher);
        }
        status.setText(say("Loading…", "Загрузка…", "Wird geladen…", "Wczytywanie…"));
        try {
            PortCrypto.init(getExternalFilesDir(null));
        } catch (IOException error) {
            refuse(say("Game storage: ", "Хранилище игры: ", "Speicher des Spiels: ", "Pamięć gry: ") + error.getMessage());
            return;
        }
        SystemInfo.gpuStrings = GameActivity::nativeGpuStrings;
        /* The on-screen pad (port.json: touch_controls, touch_controls_alpha, in the environment once Launch.attach
           ran) shows only without a controller in "auto"; for tests the intent extra "touchControls" set to "always"
           shows it with one too and wins over the option (am start ... --es touchControls always). */
        String touchOption = getIntent().getStringExtra("touchControls");
        if (touchOption == null) touchOption = android.system.Os.getenv("PORT_OPTION_TOUCH_CONTROLS");
        int touchAlpha = 100;
        try {
            String alphaOption = android.system.Os.getenv("PORT_OPTION_TOUCH_CONTROLS_ALPHA");
            if (alphaOption != null) touchAlpha = Integer.parseInt(alphaOption.trim());
        } catch (NumberFormatException ignored) { }
        TouchPad.Options pad = new TouchPad.Options();
        pad.mode = touchOption != null ? touchOption : "auto";
        pad.alphaPercent = touchAlpha;
        /* Crouch is RT held and the game has no crouch toggle: a double tap on RT keeps it held until RT is tapped
           again, except while LT aims (RT throws then, and quick throws must not latch). */
        pad.latch = TouchPad.RT;
        pad.latchBlockedBy = TouchPad.LT;
        /* touch_camera: the right stick where the finger lands ("stick") or the finger's swipe ("swipe") */
        pad.camera = TouchPad.Options.camera(android.system.Os.getenv("PORT_OPTION_TOUCH_CAMERA"));
        touchPad = new TouchPad(this, new TouchPad.Host() {
            @Override public int gameState() { return nativeTouchPadState(); }
            @Override public void pad(boolean active, int buttons, int leftTrigger, int rightTrigger, int lx, int ly, int rx, int ry) {
                nativeTouchPad(active, buttons, leftTrigger, rightTrigger, lx, ly, rx, ry);
            }
            @Override public void pointer(float x, float y) { nativePointer(x, y, false); }
            @Override public void mouseButton(boolean down) { nativeButton(down); }
            @Override public void mouseWheel(int delta) { nativeMouseWheel(delta); }
        }, pad);
        root.addView(touchPad, 1, new FrameLayout.LayoutParams(-1, -1));
        input.setPadUse(touchPad::padUsed);
        input.setRumble(this, !"0".equals(android.system.Os.getenv("PORT_OPTION_DEVICE_RUMBLE")));
    }

    /** The frame cap: the launcher's "fps_limit" (a number, or "display" for the screen's highest rate), never
     *  above the screen's highest rate; without the launcher 60 (or the nearest screen rate). The host limits
     *  frames to it with every renderer. */
    private int fpsLimit() {
        int[] rates = displayRates();
        int highest = rates.length > 0 ? rates[rates.length - 1] : 60;
        String chosen = android.system.Os.getenv("PORT_OPTION_FPS_LIMIT");
        if ("display".equals(chosen)) return highest;
        if (chosen != null && chosen.matches("[0-9]{1,3}")) return Math.max(10, Math.min(Integer.parseInt(chosen), highest));
        int best = highest;
        for (int rate : rates) if (Math.abs(rate - 60) < Math.abs(best - 60)) best = rate;
        return best;
    }

    /** The screen rate to ask for: the lowest one at or above the cap, so a 30 or 40 fps cap keeps 60 Hz. */
    private int displayRateFor(int cap) {
        int[] rates = displayRates();
        for (int rate : rates) if (rate >= cap) return rate;
        return rates.length > 0 ? rates[rates.length - 1] : 60;
    }

    /** The screen's refresh rates at its current size, rounded, lowest first. */
    private int[] displayRates() {
        android.view.Display display = getWindowManager().getDefaultDisplay();
        android.view.Display.Mode current = display.getMode();
        java.util.TreeSet<Integer> rates = new java.util.TreeSet<>();
        for (android.view.Display.Mode mode : display.getSupportedModes())
            if (mode.getPhysicalWidth() == current.getPhysicalWidth() && mode.getPhysicalHeight() == current.getPhysicalHeight()
                && mode.getRefreshRate() >= 1 && mode.getRefreshRate() <= 1000)
                rates.add(Math.round(mode.getRefreshRate()));
        if (rates.isEmpty()) rates.add(Math.round(display.getRefreshRate()));
        int[] out = new int[rates.size()];
        int i = 0;
        for (int rate : rates) out[i++] = rate;
        return out;
    }

    /* A gamepad connected or removed: the on-screen pad hides or comes back, and the game is told. */
    private final android.hardware.input.InputManager.InputDeviceListener devices =
        new android.hardware.input.InputManager.InputDeviceListener() {
            @Override public void onInputDeviceAdded(int id) {
                if (touchPad != null) touchPad.deviceAdded(id);
                if (started) input.announce();
            }
            @Override public void onInputDeviceChanged(int id) { }
            @Override public void onInputDeviceRemoved(int id) {
                if (touchPad != null) touchPad.deviceRemoved();
                if (started) input.release();
            }
        };

    private void startIfReady() {
        if (started || !surfaceReady || displayWidth == 0) return;
        File userdata = new File(getExternalFilesDir(null), "userdata");
        if (!userdata.isDirectory() && !userdata.mkdirs()) { refuse(say("Could not create ", "Не удалось создать ", "Konnte nicht angelegt werden: ", "Nie udało się utworzyć ") + userdata); return; }
        String renderer = launch != null && launch.renderer() != null ? launch.renderer() : "gles";
        int fps = fpsLimit();
        android.util.Log.i(PortConfig.LOG_TAG, "frame rate limit " + fps + " fps (option " + android.system.Os.getenv("PORT_OPTION_FPS_LIMIT")
            + "), screen rate " + displayRateFor(fps) + " Hz");
        int error = nativeConfigure(fps, getIntent().getIntExtra("queryWaitUs", 0), getIntent().getIntExtra("precacheWaitUs", 50), false);
        if (error == 0) error = nativeStart(userdata.getAbsolutePath(), renderer, false, displayWidth, displayHeight, 0);
        if (error != 0) { refuse(say("Could not start the game thread: ", "Не удалось запустить игровой поток: ",
            "Der Spiel-Thread konnte nicht gestartet werden: ", "Nie udało się uruchomić wątku gry: ") + error); return; }
        started = true;
        input.announce();
        if (touchPad != null) touchPad.start();
        if (launch != null) launch.starting();
        int counter = FpsCounter.mode(android.system.Os.getenv("PORT_OPTION_FPS_COUNTER"), FpsCounter.OFF);
        if (counter != FpsCounter.OFF) {
            float scale = FpsCounter.hudScale(getResources().getDisplayMetrics().density);
            if (counter == FpsCounter.FRAME_RATE) fpsOverlay = FpsOverlay.frameRateOnly(this, scale, GameActivity::nativeFrameTimes);
            else fpsOverlay = new FpsOverlay(this, scale, GameActivity::nativeFrameTimes, counter == FpsCounter.SYSTEM
                ? new SystemInfo(this, renderer, displayWidth, displayHeight, fps,
                    getDisplay() != null ? getDisplay().getRefreshRate() : 0) : null);
            root.addView(fpsOverlay, 1, new FrameLayout.LayoutParams(-1, -1));
            fpsOverlay.start();
        }
        handler.post(progress);
    }

    /** The game's state twice a second: Integer.MAX_VALUE once a frame was shown, MIN_VALUE while it runs
     *  without one, else its exit code. */
    private final Runnable progress = new Runnable() {
        @Override public void run() {
            int result = nativeStatus();
            if (result == Integer.MAX_VALUE) {
                status.setVisibility(View.GONE);
                hideSplash(250);
                if (launch != null) launch.firstFrame(root);
            } else if (result != Integer.MIN_VALUE) {
                if (result != 0 && getIntent().getBooleanExtra("crash.watched", false)) {
                    /* The crash monitor (GameWatchActivity) shows the report; without it the message below stays. */
                    setResult(RESULT_FIRST_USER, new Intent().putExtra("crash.exitCode", result));
                    finish();
                    android.os.Process.killProcess(android.os.Process.myPid());
                    return;
                }
                if (launch != null) launch.exited(result);
                status.setText(String.format(java.util.Locale.ROOT, say("The game stopped: code %d. Log: userdata/%s",
                    "Игра остановилась: код %d. Журнал: userdata/%s", "Das Spiel wurde beendet: Code %d. Protokoll: userdata/%s",
                    "Gra zatrzymała się: kod %d. Dziennik: userdata/%s"), result, PortConfig.LOG_FILE));
                hideSplash(0);
                status.setVisibility(View.VISIBLE);
                return;
            }
            handler.postDelayed(this, 500);
        }
    };

    /** A message in the launcher's language (the device's without the launcher). */
    private String say(String english, String russian, String german, String polish) {
        String language = launch != null ? launch.language() : java.util.Locale.getDefault().getLanguage();
        switch (language) {
            case "ru": case "uk": case "be": return russian;
            case "de": return german;
            case "pl": return polish;
            default: return english;
        }
    }

    private void refuse(String message) {
        if (launch != null) launch.failed(message);
        status.setText(message);
        hideSplash(0);
        status.setVisibility(View.VISIBLE);
    }

    /** Takes the loading splash away: faded out over fadeMs, or at once. */
    private void hideSplash(int fadeMs) {
        if (splash == null) return;
        android.widget.ImageView shown = splash;
        splash = null;
        if (fadeMs <= 0) { root.removeView(shown); return; }
        shown.animate().alpha(0f).setDuration(fadeMs).withEndAction(() -> root.removeView(shown)).start();
    }

    @Override public void surfaceCreated(SurfaceHolder holder) { nativeSurface(holder.getSurface()); surfaceReady = true; startIfReady(); }
    @Override public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        displayWidth = width;
        displayHeight = height;
        nativeSurface(holder.getSurface());
        startIfReady();
    }
    @Override public void surfaceDestroyed(SurfaceHolder holder) { surfaceReady = false; input.release(); nativeSurface(null); }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (!started) return;
        if (focused) input.announce(); else input.release();
    }
    @Override protected void onResume() {
        super.onResume();
        ((android.hardware.input.InputManager) getSystemService(INPUT_SERVICE)).registerInputDeviceListener(devices, handler);
        nativePause(false);
        if (fpsOverlay != null) fpsOverlay.start();
        if (touchPad != null && started) touchPad.start();
    }
    @Override protected void onPause() {
        input.rumbleOff();
        if (touchPad != null) touchPad.stop();
        ((android.hardware.input.InputManager) getSystemService(INPUT_SERVICE)).unregisterInputDeviceListener(devices);
        if (fpsOverlay != null) fpsOverlay.stop();
        nativePause(true);
        super.onPause();
    }
    @Override protected void onDestroy() { handler.removeCallbacks(progress); super.onDestroy(); }

    /** Gamepad buttons go to the game as XInput (GameInput); keyboard keys as Windows virtual-key codes. */
    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        if (started && input.key(event)) return true;
        int vk = virtualKey(event.getKeyCode());
        if (vk != 0 && started) {
            nativeKey(vk, event.getAction() == KeyEvent.ACTION_DOWN);
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (started && input.motion(event)) return true;
        return super.dispatchGenericMotionEvent(event);
    }

    private static int virtualKey(int keyCode) {
        switch (keyCode) {
            case KeyEvent.KEYCODE_ESCAPE: case KeyEvent.KEYCODE_BACK: return 0x1B;
            case KeyEvent.KEYCODE_ENTER: return 0x0D;
            case KeyEvent.KEYCODE_SPACE: return 0x20;
            case KeyEvent.KEYCODE_DPAD_LEFT: return 0x25;
            case KeyEvent.KEYCODE_DPAD_UP: return 0x26;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return 0x27;
            case KeyEvent.KEYCODE_DPAD_DOWN: return 0x28;
            default:
                if (keyCode >= KeyEvent.KEYCODE_A && keyCode <= KeyEvent.KEYCODE_Z) return 'A' + keyCode - KeyEvent.KEYCODE_A;
                if (keyCode >= KeyEvent.KEYCODE_0 && keyCode <= KeyEvent.KEYCODE_9) return '0' + keyCode - KeyEvent.KEYCODE_0;
                return 0;
        }
    }
}
