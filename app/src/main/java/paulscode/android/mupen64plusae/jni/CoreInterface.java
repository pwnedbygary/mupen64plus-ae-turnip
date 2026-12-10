/*
 * Mupen64PlusAE, an N64 emulator for the Android platform
 * 
 * Copyright (C) 2013 Paul Lamb
 * 
 * This file is part of Mupen64PlusAE.
 * 
 * Mupen64PlusAE is free software: you can redistribute it and/or modify it under the terms of the
 * GNU General Public License as published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 * 
 * Mupen64PlusAE is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License along with Mupen64PlusAE. If
 * not, see <http://www.gnu.org/licenses/>.
 * 
 * Authors: Paul Lamb, littleguy77
 */
package paulscode.android.mupen64plusae.jni;

import android.content.Context;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.text.TextUtils;
import android.util.Log;
import android.util.SparseArray;
import android.view.Surface;

import com.sun.jna.Callback;
import com.sun.jna.JNIEnv;
import com.sun.jna.Library;
import com.sun.jna.Memory;
import com.sun.jna.Native;
import com.sun.jna.Pointer;
import com.sun.jna.platform.linux.LibC;
import com.sun.jna.ptr.IntByReference;
import com.sun.jna.ptr.PointerByReference;

import java.io.File;

import org.apache.commons.compress.archivers.sevenz.SevenZArchiveEntry;
import org.apache.commons.compress.archivers.sevenz.SevenZFile;
import org.apache.commons.compress.utils.IOUtils;
import org.apache.commons.io.FileUtils;
import org.apache.commons.io.output.ByteArrayOutputStream;

import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import paulscode.android.mupen64plusae.persistent.AppData;
import paulscode.android.mupen64plusae.persistent.GlobalPrefs;
import paulscode.android.mupen64plusae.util.FileUtil;
import paulscode.android.mupen64plusae.util.RomHeader;
import paulscode.android.mupen64plusae.util.SevenZInputStream;

/**
 * Call-outs made from Java to the native core library. Any function names changed here should
 * also be changed in the corresponding C code, and vice versa.
 *
 * @see CoreService
 */
@SuppressWarnings({"SameParameterValue", "UnusedReturnValue", "unused", "ConstantConditions", "FieldCanBeLocal", "WeakerAccess", "RedundantSuppression"})
public
class CoreInterface
{
    static {
        // This is needed for JNI_OnLoad on ae-bridge. ae-bridge needs it to call
        // mJavaVM->AttachCurrentThread(&env, nullptr) and mJavaVM->DetachCurrentThread()
        System.loadLibrary( "ae-bridge" );
    }

    interface OnStateCallbackListener
    {
        /**
         * Called when an emulator state/parameter has changed
         *
         * @param paramChanged The parameter ID.
         * @param newValue The new value of the parameter.
         */
        void onStateCallback( int paramChanged, int newValue );
    }

    public interface OnFpsChangedListener
    {
        /**
         * Called when the frame rate has changed.
         *
         * @param newValue The new FPS value.
         */
        void onFpsChanged( int newValue );
    }

    /**
     * Generic library functions
     */
    public interface PluginLibrary extends Library {

        interface DebugCallback extends Callback {
            void invoke(Pointer Context, int level, String message);
        }

        int PluginStartup(Pointer CoreLibHandle, Pointer Context, DebugCallback debugCallBack);

        int PluginGetVersion(IntByReference PluginType, IntByReference PluginVersion, IntByReference APIVersion, PointerByReference PluginNamePtr, IntByReference Capabilities);

        int PluginShutdown();
    }

    final static long MAX_7ZIP_FILE_SIZE = 100*1024*1024;
    // Mirrors CART_ROM_MAX_SIZE in the core (memory.h); larger files are rejected
    // before allocating the native copy.
    private static final int MAX_ROM_SIZE = 0x10000000;
    private static final String TAG = "CoreInterface";

    // Core state callbacks - used by NativeImports
    private final ArrayList<OnStateCallbackListener> mStateCallbackListeners = new ArrayList<>();
    private final Object mStateCallbackLock = new Object();

    //Frame rate info - used by ae-vidext
    private final ArrayList<OnFpsChangedListener> mFpsListeners = new ArrayList<>();

    private final CoreLibrary mMupen64PlusLibrary = Native.load("mupen64plus-core", CoreLibrary.class);
    private final AeBridgeLibrary mAeBridgeLibrary = Native.load("ae-bridge", AeBridgeLibrary.class, Collections.singletonMap(Library.OPTION_ALLOW_OBJECTS, Boolean.TRUE));
    private final AndroidAudioLibrary mAndroidAudioLibrary = Native.load("mupen64plus-audio-android", AndroidAudioLibrary.class);
    private final AndroidAudioLibrary mAndroidAudioLibraryFp = Native.load("mupen64plus-audio-android-fp", AndroidAudioLibrary.class);
    private AppData.AudioPlugin mSelectedAudioPlugin = AppData.AudioPlugin.DUMMY;
    private GlobalPrefs mGlobalPrefs = null;
    private final HashMap<CoreTypes.m64p_plugin_type, PluginLibrary> mPlugins = new HashMap<>();

    private Pointer mCoreContext;

    private final SparseArray<String> mGbRomPaths = new SparseArray<>(4);
    private final SparseArray<String> mGbRamPaths = new SparseArray<>(4);
    private String mDdRom = null;
    private String mDdDisk = null;
    private static final String GB_ROM_NAME = "gb_rom.gb";
    private static final String GB_RAM_NAME = "gb_ram.gb";
    private static final String DD_ROM_NAME = "dd_rom.n64";
    private static final String DD_DISK_NAME = "dd_disk.ndd";
    private File mWorkingPath = null;

    private final HashMap<CoreTypes.m64p_plugin_type, Pointer> mPluginContext = new HashMap<>();

    private final CoreLibrary.DebugCallback mDebugCallBackCore = this::DebugCallback;

    private final PluginLibrary.DebugCallback mDebugCallBackPlugin = this::DebugCallback;

    private final CoreLibrary.StateCallback mStateCallBack = new CoreLibrary.StateCallback() {

        /**
         * Callback for when an emulator's state/parameter has changed.
         *
         * @param param_type The changed parameter's ID.
         * @param new_value The new value of the changed parameter.
         * see mupen64plus-ae/app/src/main/jni/ae-bridge/ae_imports.cpp
         */
        public void invoke(Pointer Context, int param_type, int new_value) {
            synchronized(mStateCallbackLock)
            {
                for(int i = mStateCallbackListeners.size(); i > 0; i-- )
                {
                    // Traverse the list backwards in case any listeners remove themselves
                    mStateCallbackListeners.get( i - 1 ).onStateCallback( param_type, new_value );
                }
            }
        }
    };

    private final CoreTypes.m64p_media_loader.get_gb_cart_rom mGbCartRomCallback = (cb_data, controller_num) -> {
        if (new File(mGbRomPaths.get(controller_num + 1)).exists()) {
            return mGbRomPaths.get(controller_num + 1);
        } else {
            return null;
        }
    };

    private final CoreTypes.m64p_media_loader.get_gb_cart_ram mGbCartRamCallback = (cb_data, controller_num) -> {
        if (new File(mGbRamPaths.get(controller_num + 1)).exists()) {
            return mGbRamPaths.get(controller_num + 1);
        } else {
            return null;
        }
    };

    private final CoreTypes.m64p_media_loader.get_dd_rom mDdRomCallback = cb_data -> {
        if (new File(mDdRom).exists()) {
            return mDdRom;
        } else {
            return null;
        }
    };

    private final CoreTypes.m64p_media_loader.get_dd_disk mDdDiskCallback = cb_data -> {
        if (new File(mDdDisk).exists()) {
            return mDdDisk;
        } else {
            return null;
        }
    };

    private final AeBridgeLibrary.FpsCounterCallback mFpsCounterCallback = fps -> {
        synchronized (mFpsListeners)
        {
            for (OnFpsChangedListener listener: mFpsListeners) {
                listener.onFpsChanged(fps);
            }
        }
    };

    private final CoreTypes.m64p_media_loader mMediaLoaderCallbacks = new CoreTypes.m64p_media_loader();

    CoreInterface()
    {
        mMediaLoaderCallbacks.cb_data = null;
        mMediaLoaderCallbacks.gbCartRomCallback = mGbCartRomCallback;
        mMediaLoaderCallbacks.gbCartRamCallback = mGbCartRamCallback;
        mMediaLoaderCallbacks.ddRomRegionCallback = null;
        mMediaLoaderCallbacks.ddRomCallback = mDdRomCallback;
        mMediaLoaderCallbacks.ddDiskCallback = mDdDiskCallback;
    }

    void setWorkingPath(String path) {
        mWorkingPath = new File(path);

        mDdRom = mWorkingPath + "/" + DD_ROM_NAME;
        mDdDisk = mWorkingPath + "/"; // Need to add the actual disk name later

        for (int player = 1; player <= 4; ++player) {
            mGbRomPaths.put(player, mWorkingPath + "/player" + player + "_" + GB_ROM_NAME);
            mGbRamPaths.put(player, mWorkingPath + "/player" + player + "_" + GB_RAM_NAME);
        }
    }

    private void DebugCallback(Pointer Context, int level, String message)
    {
        if (level == CoreTypes.m64p_msg_level.M64MSG_ERROR.ordinal())
            Log.e(Context.getString(0), message);
        else if (level == CoreTypes.m64p_msg_level.M64MSG_WARNING.ordinal())
            Log.w(Context.getString(0), message);
        else if (level == CoreTypes.m64p_msg_level.M64MSG_INFO.ordinal())
            Log.i(Context.getString(0), message);
        else if (level == CoreTypes.m64p_msg_level.M64MSG_STATUS.ordinal())
            Log.d(Context.getString(0), message);
        else if (level == CoreTypes.m64p_msg_level.M64MSG_VERBOSE.ordinal())
        {
            Log.v(Context.getString(0), message);
        } else {
            Log.v(Context.getString(0), message);
        }
    }

    boolean openRom(Context context, String romFileUri)
    {
        final Uri uri = Uri.parse(romFileUri);

        try (ParcelFileDescriptor parcelFileDescriptor =
                     context.getContentResolver().openFileDescriptor(uri, "r")) {
            if (parcelFileDescriptor == null) {
                return false;
            }

            // Stream the ROM straight into the native buffer the core copies from.
            // Reading the whole file into a Java byte[] first (the old path) needs
            // two to three times the ROM size in the app heap, which fails for ROMs
            // above ~64 MiB on devices with a small heap (issue #56).
            final long statSize = parcelFileDescriptor.getStatSize();
            if (statSize > 0 && statSize <= Integer.MAX_VALUE) {
                return openRomStream(new FileInputStream(parcelFileDescriptor.getFileDescriptor()),
                        (int) statSize);
            }

            // Providers that report no size (pipe-backed documents) keep the
            // buffered read; such sources cannot hold a large cartridge.
            return openRom(context, context.getContentResolver().openInputStream(uri));
        } catch (Exception | OutOfMemoryError e) {
            e.printStackTrace();
            return false;
        }
    }

    boolean openRom(Context context, InputStream inputStream)
    {
        if (inputStream == null) {
            return false;
        }

        try {
            final byte[] romBuffer = IOUtils.toByteArray(inputStream);
            return romBuffer.length > 0 && openRom(romBuffer);
        } catch (IOException | OutOfMemoryError e) {
            e.printStackTrace();
            return false;
        }
    }

    /**
     * Copies {@code romLength} bytes from the stream into one native allocation and
     * opens it, so the ROM never occupies the Java heap. Only a small chunk buffer
     * is allocated in Java.
     */
    private boolean openRomStream(InputStream inputStream, int romLength)
    {
        if (romLength <= 0 || romLength > MAX_ROM_SIZE) {
            Log.e(TAG, "ROM size " + romLength + " is outside the supported range");
            return false;
        }

        try {
            final Pointer parameter = new Memory(romLength);
            final byte[] chunk = new byte[1024 * 1024];
            int total = 0;

            while (total < romLength) {
                final int read = inputStream.read(chunk, 0, Math.min(chunk.length, romLength - total));
                if (read <= 0) {
                    break;
                }
                parameter.write(total, chunk, 0, read);
                total += read;
            }

            if (total != romLength) {
                Log.e(TAG, "ROM read stopped after " + total + " of " + romLength + " bytes");
                return false;
            }

            return mMupen64PlusLibrary.CoreDoCommand(
                    CoreTypes.m64p_command.M64CMD_ROM_OPEN.ordinal(), romLength, parameter) == 0;
        } catch (Exception | OutOfMemoryError e) {
            e.printStackTrace();
            return false;
        }
    }

    boolean openRom(byte[] romBuffer)
    {
        final int romLength = romBuffer.length;

        try {
            final Pointer parameter = new Memory(romLength);
            parameter.write(0, romBuffer, 0, romBuffer.length);
            return mMupen64PlusLibrary.CoreDoCommand(
                    CoreTypes.m64p_command.M64CMD_ROM_OPEN.ordinal(), romLength, parameter) == 0;
        } catch (OutOfMemoryError e) {
            e.printStackTrace();
            return false;
        }
    }

    private byte[] extractZip(Context context, String romFileName, String zipPathUri) {

        byte[] returnData = null;

        boolean lbFound = false;

        try (ParcelFileDescriptor parcelFileDescriptor = context.getContentResolver().openFileDescriptor(Uri.parse(zipPathUri), "r");
             ZipInputStream zipfile = new ZipInputStream(new FileInputStream(parcelFileDescriptor.getFileDescriptor()))) {

            ZipEntry zipEntry = zipfile.getNextEntry();
            while (zipEntry != null && !lbFound) {

                final String entryName = new File(zipEntry.getName()).getName();
                lbFound = (entryName.equals(romFileName) || romFileName == null) && !zipEntry.isDirectory();

                if (lbFound) {

                    ByteArrayOutputStream streamBuilder = new ByteArrayOutputStream();
                    int numBytesRead;
                    byte[] tempBuffer = new byte[1024*1024];

                    while ( (numBytesRead = zipfile.read(tempBuffer)) != -1 ){
                        streamBuilder.write(tempBuffer, 0, numBytesRead);
                    }

                    returnData = streamBuilder.toByteArray();
                }

                zipEntry = zipfile.getNextEntry();
            }
        } catch (Exception|OutOfMemoryError e) {
            Log.w(TAG, e);
            returnData = null;
        }

        if (returnData != null && returnData.length == 0) {
            returnData = null;
        }

        return returnData;
    }

    private byte[] extractSevenZ(Context context, String romFileName, String zipPath)
    {
        if (!AppData.IS_NOUGAT) {
            return null;
        }

        byte[] returnData = null;

        boolean lbFound = false;

        try (ParcelFileDescriptor parcelFileDescriptor = context.getContentResolver().openFileDescriptor(Uri.parse(zipPath), "r")) {
            if (parcelFileDescriptor != null) {
                FileInputStream fileInputStream = new FileInputStream(parcelFileDescriptor.getFileDescriptor());

                SevenZFile zipFile = new SevenZFile(fileInputStream.getChannel());
                SevenZArchiveEntry zipEntry;

                while( (zipEntry = zipFile.getNextEntry()) != null && !lbFound)
                {
                    InputStream zipStream = new SevenZInputStream(zipFile);
                    final String entryName = new File(zipEntry.getName()).getName();

                    lbFound = (entryName.equals(romFileName) || romFileName == null) && zipEntry.getSize() > 0;

                    if (lbFound) {
                        returnData = new byte[(int) zipEntry.getSize()];

                        int numBytesRead = 0;

                        while (numBytesRead < returnData.length) {
                            numBytesRead += zipStream.read(returnData, numBytesRead, returnData.length - numBytesRead);
                        }

                        if (numBytesRead != returnData.length) {
                            returnData = null;
                        }
                    }
                }
            }
        } catch (Exception|OutOfMemoryError e) {
            Log.w(TAG, e);
            returnData = null;
        }

        return returnData;
    }

    boolean openZip(Context context, String zipPathUri, String romName)
    {
        byte[] romBuffer = null;
        final RomHeader romHeader = new RomHeader(context, Uri.parse(zipPathUri));

        if (romHeader.isZip) {
            romBuffer = extractZip(context, romName, zipPathUri);
        } else if (romHeader.is7Zip) {
            romBuffer = extractSevenZ(context, romName, zipPathUri);
        }

        return romBuffer != null && openRom(romBuffer);
    }

    public void setGbRomPath(Context context, SparseArray<String> romUris)
    {
        for (int player = 1; player <= 4; ++player) {

            if (!TextUtils.isEmpty(romUris.get(player))) {
                byte[] romBuffer;
                final RomHeader romHeader = new RomHeader(context, Uri.parse(romUris.get(player)));

                if (romHeader.isZip || romHeader.is7Zip) {

                    if (romHeader.isZip) {
                        romBuffer = extractZip(context, null, romUris.get(player));
                    } else {
                        romBuffer = extractSevenZ(context, null, romUris.get(player));
                    }

                    if (romBuffer != null) {
                        try {
                            FileUtils.writeByteArrayToFile(new File(mGbRomPaths.get(player)), romBuffer);
                        } catch (IOException e) {
                            e.printStackTrace();
                        }
                    }
                } else {
                    FileUtil.copySingleFile(context, Uri.parse(romUris.get(player)), new File(mGbRomPaths.get(player)));
                }
            }
        }
    }

    public void setGbRamPath(Context context, SparseArray<String> ramUri)
    {
        for (int player = 1; player <= 4; ++player) {
            if (!TextUtils.isEmpty(ramUri.get(player))) {
                FileUtil.copySingleFile(context, Uri.parse(ramUri.get(player)), new File(mGbRamPaths.get(player)));
            }
        }
    }

    public void setDdRomPath(Context context, String ddRomUri)
    {
        if (TextUtils.isEmpty(ddRomUri)) {
            return;
        }

        byte[] romBuffer;
        final RomHeader romHeader = new RomHeader(context, Uri.parse(ddRomUri));

        if (romHeader.isZip || romHeader.is7Zip) {

            if (romHeader.isZip) {
                romBuffer = extractZip(context, null, ddRomUri);
            } else {
                romBuffer = extractSevenZ(context, null, ddRomUri);
            }

            if (romBuffer != null) {
                try {
                    FileUtils.writeByteArrayToFile(new File(mDdRom), romBuffer);
                    Log.i(TAG, "Copied DD ROM: " + mDdRom);
                } catch (IOException e) {
                    e.printStackTrace();
                }
            }
        } else {
            Log.i(TAG, "Copying DD ROM: " + ddRomUri);
            FileUtil.copySingleFile(context, Uri.parse(ddRomUri), new File(mDdRom));
        }
    }

    public void setDdDiskPath(Context context, String filename, String ddDiskUri)
    {
        if (TextUtils.isEmpty(ddDiskUri)) {
            return;
        }

        mDdDisk += filename;

        byte[] romBuffer;
        final RomHeader romHeader = new RomHeader(context, Uri.parse(ddDiskUri));

        if (romHeader.isZip || romHeader.is7Zip) {

            if (romHeader.isZip) {
                romBuffer = extractZip(context, null, ddDiskUri);
            } else {
                romBuffer = extractSevenZ(context, null, ddDiskUri);
            }

            if (romBuffer != null) {
                try {
                    FileUtils.writeByteArrayToFile(new File(mDdDisk), romBuffer);
                    Log.i(TAG, "Copied DD Disk: " + mDdDisk);
                } catch (IOException e) {
                    e.printStackTrace();
                }
            }
        } else {
            Log.i(TAG, "Copying DD Disk: " + mDdDisk);
            FileUtil.copySingleFile(context, Uri.parse(ddDiskUri), new File(mDdDisk));
        }

    }

    public void writeGbRamData(Context context, SparseArray<String> ramUri)
    {
        for (int player = 1; player <= 4; ++player) {

            if (!TextUtils.isEmpty(ramUri.get(player))) {
                FileUtil.copyFile(context, new File(mGbRamPaths.get(player)), Uri.parse(ramUri.get(player)));
            }
        }
    }

    /* coreStartup()
     *
     * This function initializes libmupen64plus for use by allocating memory,
     * creating data structures, and loading the configuration file.
     */
    int coreStartup(String configDirPath, String dataDirPath, String userDataPath, String userCachePath,
                    boolean enable64DdSupport, boolean directNdd)
    {
        LibC.INSTANCE.setenv("XDG_DATA_HOME", userDataPath, 1);
        LibC.INSTANCE.setenv("XDG_CACHE_HOME", userCachePath, 1);

        String coreContextText = "Core";
        byte[] bytes = coreContextText.getBytes(Charset.defaultCharset());
        mCoreContext = new Memory(bytes.length + 1);
        mCoreContext.setString(0, coreContextText);

        // Keep the core callback installed so startup failures still reach the
        // Android error/warning log. Release shrinking removes routine
        // verbose/status/info logging without changing failure reporting.
        CoreLibrary.DebugCallback debugCallback = mDebugCallBackCore;
        // Comparison candidate: only explicit DD support plus a real cart route.
        // Reset on every launch so direct disks/ordinary carts cannot inherit it.
        if (LibC.INSTANCE.setenv("M64P_DD_COMBO_CART_BOOT",
                enable64DdSupport && !directNdd ? "1" : "0", 1) != 0) {
            Log.e(TAG, "Unable to configure DD combo boot comparison");
            return -1;
        }

        int returnValue = mMupen64PlusLibrary.CoreStartup(CoreLibrary.coreAPIVersion, configDirPath,
                dataDirPath, mCoreContext, debugCallback, null, mStateCallBack);
        if (returnValue == CoreTypes.m64p_error.M64ERR_SUCCESS.ordinal()) {
            // Explicit per-game DD runtime policy (P03).  This launch-policy
            // channel is independent of the debug callback and of DD startup
            // diagnostics, and it is re-issued on every launch so a DD-disabled
            // game can never inherit a previous session's mode.
            int policyResult = mMupen64PlusLibrary.CoreDoCommand(
                    CoreTypes.m64p_command.M64CMD_DD_RUNTIME_POLICY_SET.ordinal(),
                    enable64DdSupport ? 1 : 0, null);
            if (policyResult != CoreTypes.m64p_error.M64ERR_SUCCESS.ordinal()) {
                Log.w(TAG, "DD runtime policy command failed (" + policyResult +
                        "); corrected DD DMA policy cannot be applied by this core");
            }
            else {
                Log.i(TAG, "DD runtime policy set: " + (enable64DdSupport ? 1 : 0));
            }
        }
        mAeBridgeLibrary.overrideAeVidExtFuncs();
        mAeBridgeLibrary.registerFpsCounterCallback(mFpsCounterCallback);
        return returnValue;
    }

    boolean netplayInit(String host, int port)
    {
        byte[] bytes = host.getBytes(Charset.defaultCharset());
        Pointer parameterPointer = new Memory(bytes.length + 1);
        parameterPointer.setString(0, host);

        return mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_NETPLAY_INIT.ordinal(), port, parameterPointer) ==
                CoreTypes.m64p_error.M64ERR_SUCCESS.ordinal();
    }

    void netplaySetController(int controllerNum, int registration)
    {
        IntByReference parameter = new IntByReference(registration);

        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_NETPLAY_CONTROL_PLAYER.ordinal(), controllerNum, parameter.getPointer());
    }

    boolean netplayGetVersion(int netplayVersion)
    {
        IntByReference parameter = new IntByReference(0);

        return mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_NETPLAY_GET_VERSION.ordinal(), netplayVersion, parameter.getPointer()) ==
                CoreTypes.m64p_error.M64ERR_SUCCESS.ordinal();
    }

    void closeNetplay()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_NETPLAY_CLOSE.ordinal(), 0, parameter);
    }

    /**
     * Configure a custom (Turnip) Vulkan driver to be used by the parallel video plugin.
     * Must be called before the video plugin is loaded.
     *
     * @param context application context
     * @param usingParallelPlugin true when the parallel plugin will be attached
     * @param gameDriverName per-game driver override: null/empty uses the global setting,
     *     {@code "system"} (DriverPreference.VALUE_SYSTEM) forces the stock system driver
     * @param gameDriverLib library name matching gameDriverName
     */
    void setCustomVulkanDriver(Context context, boolean usingParallelPlugin, String gameDriverName, String gameDriverLib)
    {
        if (paulscode.android.mupen64plusae.preference.DriverPreference.VALUE_SYSTEM.equals(gameDriverName)) {
            mAeBridgeLibrary.setCustomVulkanDriver(null, null, null);
            return;
        }
        String driverName = TextUtils.isEmpty(gameDriverName) ? mGlobalPrefs.getGpuDriverName() : gameDriverName;
        String driverLib = TextUtils.isEmpty(gameDriverName) ? mGlobalPrefs.getGpuDriverLib() : gameDriverLib;

        if (!usingParallelPlugin || TextUtils.isEmpty(driverName) || TextUtils.isEmpty(driverLib)) {
            mAeBridgeLibrary.setCustomVulkanDriver(null, null, null);
            return;
        }

        String driverDir = new File(context.getFilesDir(), "driver/" + driverName).getAbsolutePath() + "/";
        String nativeLibDir = context.getApplicationInfo().nativeLibraryDir;
        mAeBridgeLibrary.setCustomVulkanDriver(driverDir, driverLib, nativeLibDir);
    }

    /* coreAttachPlugin()
     *
     * This function attaches the given plugin to the emulator core. There can only
     * be one plugin of each type attached to the core at any given time.
     */
    int coreAttachPlugin(CoreTypes.m64p_plugin_type pluginType, String pluginName, boolean loggingEnabled)
    {
        Log.w(TAG, "Using plugin for type: " + pluginType.name() + ":" + pluginName);

        if (pluginName.contains("dummy")) {
            Log.w(TAG, "Using dummy plugin for type: " + pluginType.name());
            return 0;
        }

        mPlugins.put(pluginType, Native.load(pluginName, PluginLibrary.class));

        IntByReference pluginTypeInt = new IntByReference(0);
        IntByReference pluginVersion = new IntByReference(0);
        IntByReference apiVersion = new IntByReference(0);
        PointerByReference pluginNameReference = new PointerByReference();
        IntByReference capabilities = new IntByReference(0);

        mPlugins.get(pluginType).PluginGetVersion(pluginTypeInt, pluginVersion, apiVersion, pluginNameReference, capabilities);

        Pointer coreHandle = mAeBridgeLibrary.loadLibrary("mupen64plus-core");
        byte[] bytes = pluginName.getBytes(Charset.defaultCharset());
        mPluginContext.put(pluginType, new Memory(bytes.length + 1));

        mPluginContext.get(pluginType).setString(0, pluginName);
        mPlugins.get(pluginType).PluginStartup(coreHandle, mPluginContext.get(pluginType), loggingEnabled ? mDebugCallBackPlugin : null);

        Pointer handle = mAeBridgeLibrary.loadLibrary(pluginName);
        return mMupen64PlusLibrary.CoreAttachPlugin(pluginType.ordinal(), handle);
    }

    void setSelectedAudioPlugin(AppData.AudioPlugin audioPlugin) {
        mSelectedAudioPlugin = audioPlugin;
    }

    void setGlobalPrefs(GlobalPrefs globalPrefs) {
        mGlobalPrefs = globalPrefs;
    }

    /* coreDetachPlugin()
     *
     * This function detaches the given plugin from the emulator core, and re-attaches
     * the 'dummy' plugin functions.
     */
    int coreDetachPlugin(CoreTypes.m64p_plugin_type pluginType)
    {
        return mMupen64PlusLibrary.CoreDetachPlugin(pluginType.ordinal());
    }

    /* coreAddCheat()
     *
     * This function will add a Cheat Function to a list of currently active cheats
     * which are applied to the open ROM.
     */
    int coreAddCheat(String cheatName, ArrayList<CoreTypes.m64p_cheat_code> codes)
    {
        CoreTypes.m64p_cheat_code cheatCode = new CoreTypes.m64p_cheat_code();
        CoreTypes.m64p_cheat_code[] codesArray = (CoreTypes.m64p_cheat_code[])cheatCode.toArray(codes.size());

        for(int index = 0; index < codes.size(); ++index) {
            codesArray[index].address = codes.get(index).address;
            codesArray[index].value = codes.get(index).value;
        }
        return mMupen64PlusLibrary.CoreAddCheat(cheatName, codesArray, codes.size());
    }

    /* coreCheatEnabled()
     *
     * This function will enable or disable a Cheat Function which is in the list of
     * currently active cheats.
     */
    int coreCheatEnabled(String cheatName, boolean enabled)
    {
        return mMupen64PlusLibrary.CoreCheatEnabled(cheatName, enabled ? 1 : 0);
    }

    void emuStart()
    {
        mMediaLoaderCallbacks.write();
        int returnValue = mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_SET_MEDIA_LOADER.ordinal(), mMediaLoaderCallbacks.size(), mMediaLoaderCallbacks.getPointer());

        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_EXECUTE.ordinal(), 0, parameter);
    }

    void emuStop()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STOP.ordinal(), 0, parameter);
    }

    void emuShutdown()
    {
        mMupen64PlusLibrary.CoreShutdown();
    }

    void closeRom()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_ROM_CLOSE.ordinal(), 0, parameter);
    }

    void emuResume()
    {
        mAeBridgeLibrary.resumeEmulator();

        if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID) {
            mAndroidAudioLibrary.resumeEmulator();
        } else if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID_FP) {
            mAndroidAudioLibraryFp.resumeEmulator();
        }

        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_RESUME.ordinal(), 0, parameter);
    }

    void emuPause()
    {
        mAeBridgeLibrary.pauseEmulator();

        if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID) {
            mAndroidAudioLibrary.pauseEmulator();
        } else if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID_FP) {
            mAndroidAudioLibraryFp.pauseEmulator();
        }

        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_PAUSE.ordinal(), 0, parameter);
    }

    void setVolume(int volume) {
        if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID) {
            mAndroidAudioLibrary.setVolume(volume);
        } else if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID_FP) {
            mAndroidAudioLibraryFp.setVolume(volume);
        }
    }

    void usingNetplay(boolean isUsingNetplay) {
        if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID) {
            mAndroidAudioLibrary.usingNetplay(isUsingNetplay ? 1 : 0);
        } else if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID_FP) {
            mAndroidAudioLibraryFp.usingNetplay(isUsingNetplay ? 1 : 0);
        }
    }

    void emuAdvanceFrame()
    {
        mAeBridgeLibrary.resumeEmulator();

        if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID) {
            mAndroidAudioLibrary.resumeEmulator();
        } else if (mSelectedAudioPlugin == AppData.AudioPlugin.ANDROID_FP) {
            mAndroidAudioLibraryFp.resumeEmulator();
        }

        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_ADVANCE_FRAME.ordinal(), 0, parameter);
    }

    void emuSetSpeed( int percent )
    {
        IntByReference parameter = new IntByReference(percent);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_SET.ordinal(), CoreTypes.m64p_core_param.M64CORE_SPEED_FACTOR.ordinal(), parameter.getPointer());
    }

    void emuSetFramelimiter( boolean enabled )
    {
        IntByReference parameter = new IntByReference(enabled ? 1 : 0);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_SET.ordinal(), CoreTypes.m64p_core_param.M64CORE_SPEED_LIMITER.ordinal(), parameter.getPointer());
    }

    void emuSetSlot( int slotID )
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STATE_SET_SLOT.ordinal(), slotID, parameter);
    }

    void emuLoadSlot()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STATE_LOAD.ordinal(), 0, parameter);
    }

    void emuSaveSlot()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STATE_SAVE.ordinal(), 1, parameter);
    }

    void emuLoadFile( String filename )
    {
        byte[] bytes = filename.getBytes(Charset.defaultCharset());
        Pointer parameterPointer = new Memory(bytes.length + 1);
        parameterPointer.setString(0, filename);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STATE_LOAD.ordinal(), 0, parameterPointer);
    }

    void emuSaveFile( String filename )
    {
        byte[] bytes = filename.getBytes(Charset.defaultCharset());
        Pointer parameterPointer = new Memory(bytes.length + 1);
        parameterPointer.setString(0, filename);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_STATE_SAVE.ordinal(), 1, parameterPointer);
    }

    void emuScreenshot()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_TAKE_NEXT_SCREENSHOT.ordinal(), 0, parameter);
    }

    void emuGameShark( boolean pressed )
    {
        IntByReference parameter = new IntByReference(pressed ? 1 : 0);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_SET.ordinal(), CoreTypes.m64p_core_param.M64CORE_INPUT_GAMESHARK.ordinal(), parameter.getPointer());
    }

    CoreTypes.m64p_emu_state emuGetState()
    {
        IntByReference state = new IntByReference();
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_QUERY.ordinal(), CoreTypes.m64p_core_param.M64CORE_EMU_STATE.ordinal(), state.getPointer());

        return CoreTypes.m64p_emu_state.getState(state.getValue());
    }

    int emuGetSpeed()
    {
        IntByReference speed = new IntByReference(100);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_QUERY.ordinal(), CoreTypes.m64p_core_param.M64CORE_SPEED_FACTOR.ordinal(), speed.getPointer());
        return speed.getValue();
    }

    boolean emuGetFramelimiter()
    {
        IntByReference enabled = new IntByReference(1);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_QUERY.ordinal(), CoreTypes.m64p_core_param.M64CORE_SPEED_LIMITER.ordinal(), enabled.getPointer());
        return enabled.getValue() == 1;
    }

    int emuGetSlot()
    {
        IntByReference slot = new IntByReference(1);
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_CORE_STATE_QUERY.ordinal(), CoreTypes.m64p_core_param.M64CORE_SAVESTATE_SLOT.ordinal(), slot.getPointer());
        return slot.getValue();
    }

    void emuReset()
    {
        Pointer parameter = null;
        mMupen64PlusLibrary.CoreDoCommand(CoreTypes.m64p_command.M64CMD_RESET.ordinal(), 0, parameter);
    }

    void setNativeWindow(Surface surface)
    {
        mAeBridgeLibrary.setNativeWindow(JNIEnv.CURRENT, surface);
    }

    void unsetNativeWindow()
    {
        mAeBridgeLibrary.unsetNativeWindow();
    }

    void emuDestroySurface()
    {
        mAeBridgeLibrary.emuDestroySurface();
    }

    void FPSEnabled(int recalc)
    {
        mAeBridgeLibrary.FPSEnabled(recalc);
    }

    void addOnStateCallbackListener( OnStateCallbackListener listener )
    {
        synchronized(mStateCallbackLock)
        {
            // Do not allow multiple instances, in case listeners want to remove themselves
            if( !mStateCallbackListeners.contains( listener ) )
                mStateCallbackListeners.add( listener );
        }
    }

    void removeOnStateCallbackListener( OnStateCallbackListener listener )
    {
        synchronized(mStateCallbackLock)
        {
            mStateCallbackListeners.remove( listener );
        }
    }

    void removeOnFpsChangedListener(OnFpsChangedListener fpsListener)
    {
        synchronized (mFpsListeners)
        {
            mFpsListeners.remove(fpsListener);
        }
    }

    void addOnFpsChangedListener(OnFpsChangedListener fpsListener, int fpsRecalcPeriod, CoreInterface coreInterface )
    {
        synchronized (mFpsListeners)
        {
            if(fpsListener != null && !mFpsListeners.contains(fpsListener))
            {
                mFpsListeners.add(fpsListener);
                coreInterface.FPSEnabled(fpsRecalcPeriod);
            }
        }
    }
}
