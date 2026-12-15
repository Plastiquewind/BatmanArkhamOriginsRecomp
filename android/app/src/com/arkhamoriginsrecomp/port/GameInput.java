package com.arkhamoriginsrecomp.port;

import android.view.InputDevice;
import android.view.InputEvent;
import android.view.KeyEvent;
import android.view.MotionEvent;

/** A physical gamepad and the touch screen, as the game reads them on Windows.
 *
 *  The gamepad is XInput controller 0 (GameActivity.nativeGamepad; the host's xinput.c reports it), in the menus as
 *  well as in play: the game reads XInput everywhere and shows the pad's buttons when it sees one. An attached pad
 *  is announced before the title screen, which asks once whether a pad is connected ("Press START", else "Click to
 *  Start"), and the game only polls pads it has already seen connected.
 *
 *  A finger on the screen is the mouse: its position is the cursor and touching is the left button. */
final class GameInput {
    private static final int PAD_UP = 0x0001, PAD_DOWN = 0x0002, PAD_LEFT = 0x0004, PAD_RIGHT = 0x0008;

    /* XINPUT_GAMEPAD: buttons from key events and from a hat D-pad, sticks with Android's y down, analog
       triggers and digital L2/R2. */
    private int padKeys, padHat;
    private float padX, padY, padRX, padRY, padLT, padRT, padKeyLT, padKeyRT;
    private boolean padPresent, touching;

    static boolean gamepad(InputEvent event) {
        int source = event.getSource();
        return (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
            || (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }

    /** The XINPUT_GAMEPAD wButtons bit of a gamepad key; L2 and R2 are the triggers. */
    private static int padButton(int key) {
        switch (key) {
            case KeyEvent.KEYCODE_DPAD_UP: return PAD_UP;
            case KeyEvent.KEYCODE_DPAD_DOWN: return PAD_DOWN;
            case KeyEvent.KEYCODE_DPAD_LEFT: return PAD_LEFT;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return PAD_RIGHT;
            case KeyEvent.KEYCODE_BUTTON_START: return 0x0010;
            case KeyEvent.KEYCODE_BUTTON_SELECT: return 0x0020;
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return 0x0040;
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return 0x0080;
            case KeyEvent.KEYCODE_BUTTON_L1: return 0x0100;
            case KeyEvent.KEYCODE_BUTTON_R1: return 0x0200;
            case KeyEvent.KEYCODE_BUTTON_A: case KeyEvent.KEYCODE_DPAD_CENTER: return 0x1000;
            case KeyEvent.KEYCODE_BUTTON_B: return 0x2000;
            case KeyEvent.KEYCODE_BUTTON_X: return 0x4000;
            case KeyEvent.KEYCODE_BUTTON_Y: return 0x8000;
            default: return 0;
        }
    }

    private static float raw(MotionEvent event, int axis) {
        float value = event.getAxisValue(axis);
        return Float.isFinite(value) ? Math.max(-1, Math.min(1, value)) : 0;
    }

    private static int stick16(float value) { return Math.round(Math.max(-1, Math.min(1, value)) * 32767); }

    private void padSubmit() {
        int lt = Math.round(255 * Math.max(padLT, padKeyLT)), rt = Math.round(255 * Math.max(padRT, padKeyRT));
        GameActivity.nativeGamepad(padPresent, padKeys | padHat, lt, rt,
            stick16(padX), stick16(-padY), stick16(padRX), stick16(-padRY));
    }

    /** A gamepad button: true when it was used. */
    boolean key(KeyEvent event) {
        if (!gamepad(event)) return false;
        int action = event.getAction();
        if (action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP) return false;
        boolean down = action == KeyEvent.ACTION_DOWN;
        int key = event.getKeyCode(), bit = padButton(key);
        if (key == KeyEvent.KEYCODE_BUTTON_L2) padKeyLT = down ? 1 : 0;
        else if (key == KeyEvent.KEYCODE_BUTTON_R2) padKeyRT = down ? 1 : 0;
        else if (bit != 0) padKeys = down ? padKeys | bit : padKeys & ~bit;
        else return false;
        padPresent = true;
        padSubmit();
        return true;
    }

    /** Gamepad sticks, triggers and a D-pad reported as a hat: true when they were used. */
    boolean motion(MotionEvent event) {
        if ((event.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK
            || event.getActionMasked() != MotionEvent.ACTION_MOVE) return false;
        padX = raw(event, MotionEvent.AXIS_X); padY = raw(event, MotionEvent.AXIS_Y);
        padRX = raw(event, MotionEvent.AXIS_Z); padRY = raw(event, MotionEvent.AXIS_RZ);
        if (padRX == 0 && padRY == 0) { padRX = raw(event, MotionEvent.AXIS_RX); padRY = raw(event, MotionEvent.AXIS_RY); }
        padLT = Math.max(0, Math.max(raw(event, MotionEvent.AXIS_LTRIGGER), raw(event, MotionEvent.AXIS_BRAKE)));
        padRT = Math.max(0, Math.max(raw(event, MotionEvent.AXIS_RTRIGGER), raw(event, MotionEvent.AXIS_GAS)));
        float hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X), hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y);
        padHat = (hatX < -.5f ? PAD_LEFT : hatX > .5f ? PAD_RIGHT : 0) | (hatY < -.5f ? PAD_UP : hatY > .5f ? PAD_DOWN : 0);
        padPresent = true;
        padSubmit();
        return true;
    }

    /** Shows an attached controller to the game before its first event (see the class comment). */
    void announce() {
        if (!padPresent && attached()) { padPresent = true; padSubmit(); }
    }

    /** Focus or the surface is gone: Android sends no further edges, so everything is released. */
    void release() {
        padKeys = padHat = 0;
        padX = padY = padRX = padRY = padLT = padRT = padKeyLT = padKeyRT = 0;
        if (padPresent) { padPresent = attached(); GameActivity.nativeGamepad(padPresent, 0, 0, 0, 0, 0, 0, 0); }
        if (touching) { touching = false; GameActivity.nativeButton(false); }
    }

    /** The first finger as the mouse, in 0..1 of the view: true when it was used. */
    boolean touch(MotionEvent event, int width, int height) {
        if (width <= 0 || height <= 0 || (event.getSource() & InputDevice.SOURCE_TOUCHSCREEN) != InputDevice.SOURCE_TOUCHSCREEN)
            return false;
        int action = event.getActionMasked();
        if (action != MotionEvent.ACTION_DOWN && action != MotionEvent.ACTION_MOVE
            && action != MotionEvent.ACTION_UP && action != MotionEvent.ACTION_CANCEL) return true;
        GameActivity.nativePointer(event.getX(0) / width, event.getY(0) / height, false);
        if (action == MotionEvent.ACTION_DOWN && !touching) { touching = true; GameActivity.nativeButton(true); }
        else if ((action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) && touching) {
            touching = false;
            GameActivity.nativeButton(false);
        }
        return true;
    }

    /** Whether a physical gamepad or joystick is attached. Fingerprint sensors that report a joystick source
     *  are not controllers. */
    static boolean attached() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice device = InputDevice.getDevice(id);
            if (device == null || device.isVirtual()) continue;
            String name = device.getName() == null ? "" : device.getName().toLowerCase(java.util.Locale.ROOT);
            if (name.contains("fingerprint") || name.startsWith("uinput-fpc") || name.startsWith("uinput-goodix")) continue;
            int sources = device.getSources();
            if ((sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK) return true;
        }
        return false;
    }
}
