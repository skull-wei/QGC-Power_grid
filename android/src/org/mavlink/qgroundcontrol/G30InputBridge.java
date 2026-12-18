package org.mavlink.qgroundcontrol;

import android.app.Activity;
import android.content.pm.ApplicationInfo;
import android.content.pm.PackageManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.lang.ref.WeakReference;
import org.json.JSONArray;
import org.json.JSONObject;
import com.skydroid.rcsdk.RCSDKManager;
import com.skydroid.rcsdk.SDKManagerCallBack;
import com.skydroid.rcsdk.KeyManager;
import com.skydroid.rcsdk.key.RemoteControllerKey;
import com.skydroid.rcsdk.common.callback.CompletionCallbackWith;
import com.skydroid.rcsdk.common.error.SkyException;

/** Read-only RCSDK input. All SDK calls and state access run on the main looper. */
public final class G30InputBridge {

    // Skydroid 遥控器厂家服务
    private static final String RC_SERVICE_PACKAGE =
            "com.skydroid.rcservice";

    private static final String RC_DAEMON_PACKAGE =
            "com.skydroid.rc_daemon";

    private static final Handler handler = new Handler(Looper.getMainLooper());
    private static boolean initialized, requested, running, connected, pending;
    private static boolean foreground, recovering;
    private static WeakReference<Activity> activityRef = new WeakReference<>(null);
    private static int generation;
    private static long lastSample, started, samples, requestTime;
    private static int[] channels = new int[0];
    private static int[] minimum = new int[0], maximum = new int[0], reference = new int[0];
    private static String error = "";
    private static volatile String snapshot = "{}";

    private G30InputBridge() { }

    // 检查指定厂家软件包是否存在且已启用
    private static boolean isPackageEnabled(
            Activity activity, String packageName) {

        if (activity == null) {
            return false;
        }

        try {
            PackageManager manager = activity.getPackageManager();

            ApplicationInfo info =
                    manager.getApplicationInfo(packageName, 0);

            return info.enabled;

        } catch (PackageManager.NameNotFoundException e) {
            return false;

        } catch (SecurityException e) {
            android.util.Log.w(
                    "G30Input",
                    "Cannot query package: " + packageName,
                    e);

            return false;
        }
    }

    // 判断当前设备是否具备 Skydroid 遥控器服务环境
    public static boolean isSupportedDevice(Activity activity) {

        if (activity == null
                || activity.isFinishing()
                || activity.isDestroyed()) {
            return false;
        }

        return isPackageEnabled(activity, RC_SERVICE_PACKAGE)
                && isPackageEnabled(activity, RC_DAEMON_PACKAGE);
    }

    // QGC 启动时请求自动采集，仅用于本地遥控器输入
    public static void requestAutoStart(Activity activity) {
        handler.post(() -> {

            if (!isSupportedDevice(activity)) {
                android.util.Log.i(
                        "G30Input",
                        "Automatic acquisition skipped: unsupported device");

                return;
            }

            // 已经请求采集或正在采集，无需重复初始化
            if (requested || running || recovering) {
                return;
            }

            activityRef = new WeakReference<>(activity);
            requested = true;

            android.util.Log.i(
                    "G30Input",
                    "Automatic input acquisition requested");

            // Activity 已在前台时直接启动
            // 否则等待原有 resume() 函数处理
            if (foreground) {
                start(activity);
            } else {
                publish();
            }
        });
    }

    public static void setEnabled(Activity activity, boolean enabled) {
        handler.post(() -> {
            activityRef = new WeakReference<>(activity);
            foreground = true;
            requested = enabled;
            if (enabled) start(activity); else stop("Stopped");
        });
    }

    public static void resume(Activity activity) {
        handler.post(() -> {
            activityRef = new WeakReference<>(activity);
            foreground = true;
            if (requested) start(activity);
        });
    }

    public static void pause() {
        handler.post(() -> { foreground = false; stop("Application paused"); });
    }

    public static void destroy() {
        handler.post(() -> { foreground = false; requested = false; stop("Activity destroyed"); });
    }

    public static void captureReference() {
        handler.post(() -> {
            if (running && connected && lastSample != 0 && SystemClock.elapsedRealtime() - lastSample < 500) {
                reference = channels.clone();
                minimum = channels.clone();
                maximum = channels.clone();
                publish();
            }
        });
    }

    public static String getSnapshot() { return snapshot; }

    private static void publish() {
        long age = lastSample == 0 ? -1 : SystemClock.elapsedRealtime() - lastSample;
        try {
            JSONObject value = new JSONObject();
            value.put("session", generation);
            value.put("running", running);
            value.put("requested", requested);
            value.put("recovering", recovering);
            value.put("connected", connected);
            value.put("valid", running && connected && age >= 0 && age < 500 && error.isEmpty());
            value.put("ageMs", age);
            value.put("samples", samples);
            value.put("hz", samples > 1 ? (samples - 1) * 1000.0 / Math.max(1, lastSample - started) : 0);
            value.put("error", error);
            JSONArray values = new JSONArray();
            for (int channel : channels) values.put(channel);
            value.put("channels", values);
            value.put("minimum", new JSONArray(minimum));
            value.put("maximum", new JSONArray(maximum));
            value.put("reference", new JSONArray(reference));
            snapshot = value.toString();
        } catch (org.json.JSONException e) {
            android.util.Log.e("G30Input", "Cannot serialize input", e);
        }
    }

    private static void start(Activity activity) {
        if (running) return;
        handler.removeCallbacks(retry);
        recovering = false;
        running = true;
        connected = false;
        pending = false;
        channels = new int[0];
        lastSample = samples = started = 0;
        requestTime = SystemClock.elapsedRealtime();
        minimum = maximum = reference = new int[0];
        error = "Connecting";
        final int session = ++generation;
        try {
            // initSDK supports replacing the callback. Old asynchronous replies are generation-checked.
            RCSDKManager.INSTANCE.initSDK(activity.getApplicationContext(), new SDKManagerCallBack() {
                public void onRcConnected() {
                    handler.post(() -> {
                        if (session != generation || !running) return;
                        connected = true;
                        error = "";
                        publish();
                    });
                }
                public void onRcConnectFail(SkyException e) {
                    handler.post(() -> {
                        if (session != generation) return;
                        recover("RC connection failed: " + e);
                    });
                }
                public void onRcDisconnect() {
                    handler.post(() -> {
                        if (session != generation) return;
                        recover("RC disconnected");
                    });
                }
            });
            initialized = true;
            RCSDKManager.INSTANCE.setMainThreadCallBack(true);
            RCSDKManager.INSTANCE.connectToRC();
            handler.post(poll);
        } catch (Exception | LinkageError e) {
            requested = false;
            stop("SDK initialization: " + e);
        }
        publish();
    }

    private static void stop(String reason) {
        handler.removeCallbacks(retry);
        recovering = false;
        running = connected = pending = false;
        ++generation;
        handler.removeCallbacks(poll);
        channels = new int[0];
        lastSample = 0;
        error = reason;
        if (initialized) {
            try { RCSDKManager.INSTANCE.disconnectRC(); }
            catch (Exception | LinkageError e) { error += ": " + e; }
        }
        publish();
    }

    private static final Runnable retry = () -> {
        Activity activity = activityRef.get();
        if (requested && foreground && activity != null && !activity.isFinishing() && !activity.isDestroyed()) {
            start(activity);
        }
    };

    private static void recover(String reason) {
        stop(reason);
        if (requested && foreground) {
            recovering = true;
            android.util.Log.w("G30Input", reason + "; retrying acquisition with a new session");
            publish();
            handler.postDelayed(retry, 1500);
        }
    }

    private static final Runnable poll = new Runnable() {
        public void run() {
            if (!running) return;
            long now = SystemClock.elapsedRealtime();
            if (!connected && now - requestTime > 5000) {
                recover("RC connection timed out");
                return;
            }
            if (pending && now - requestTime > 1000) {
                recover("Channel request timed out");
                return;
            }
            if (connected && !pending) {
                pending = true;
                requestTime = now;
                final int session = generation;
                try {
                    KeyManager.INSTANCE.get(RemoteControllerKey.INSTANCE.getKeyChannels(), new CompletionCallbackWith<int[]>() {
                        public void onSuccess(int[] values) {
                            final int[] copy = values == null ? new int[0] : values.clone();
                            handler.post(() -> {
                                if (session != generation || !running || !connected) return;
                                pending = false;
                                channels = copy;
                                if (copy.length == 0) {
                                    lastSample = 0;
                                    error = "Empty channel response";
                                } else {
                                    if (minimum.length != copy.length) {
                                        minimum = copy.clone();
                                        maximum = copy.clone();
                                    }
                                    for (int i = 0; i < copy.length; ++i) {
                                        minimum[i] = Math.min(minimum[i], copy[i]);
                                        maximum[i] = Math.max(maximum[i], copy[i]);
                                    }
                                    lastSample = SystemClock.elapsedRealtime();
                                    if (samples++ == 0) started = lastSample;
                                    error = "";
                                }
                                publish();
                            });
                        }
                        public void onFailure(SkyException e) {
                            handler.post(() -> {
                                if (session != generation) return;
                                pending = false;
                                channels = new int[0];
                                lastSample = 0;
                                error = String.valueOf(e);
                                publish();
                            });
                        }
                    });
                } catch (Exception | LinkageError e) { stop("Channel read: " + e); return; }
            }
            publish();
            handler.postDelayed(this, 100);
        }
    };
}
