package com.mh4u.port;

import android.content.Context;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import android.util.Log;

import java.io.File;
import java.io.FileDescriptor;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * The app's own folder: settings, log, launch.txt, game_folder.txt and the user folder (user/: the saves, the extra
 * data, mods, mh4u.ini). It is the external files folder, Android/data/com.mh4u.native/files, unless the app can't
 * write there.
 *
 * On Android 11 and later a file or folder made in Android/data by another app (a file manager working through
 * Shizuku, or adb) keeps that app as its owner, and nothing in this app can write it again (MHGU for Android's gu-native #176:
 * "open failed: EACCES" saving game_folder.txt). ensure(), at every start before anything is written:
 *  - gives back to the app what it can: a file it can't write, in a folder it can, is copied and put in its place
 *    (now the app's); a folder it can't write is copied whole beside it first (<name>.mine-dir.tmp), then renamed aside
 *    (<name>.other-app-<date>, kept: nothing of it is deleted) and the copy takes its name; a folder that can't be
 *    copied whole stays as it is. Only the app's own folders (user/, save_import/, save_backups/: a test run's folders
 *    made by adb, a save a file manager put in) and its files at the top; never a game folder or anything else a player
 *    put there. The save's tree (user/sdmc/...) is looked at all the way down;
 *  - if the folder itself can't be written (EACCES / EPERM, never a full or read-only storage, never a missing mount),
 *    moves to the private folder (files/ of the app's internal storage) for good: home.txt there says so, the app's own
 *    files of the old folder (its small files at the top, user/, save_import/, save_backups/) are copied (copied, never
 *    moved; anything else a player put there is left alone), and the player is told once (movedNotice).
 * GameFolderActivity runs it on a thread of its own, behind its plain screen: the copies can take a while.
 * app_native/android_main.cpp reads home.txt too, so the game and these screens always use the same folder. The same
 * as MHGU for Android's AppHome.
 */
final class AppHome {
    private static final String TAG = "MHXX";
    private static final String MARK = "home.txt", MOVED = "home_moved.txt";
    // (what is never copied or repaired: what is made again)
    private static final String[] SKIP = {"cache", "shots"};

    private AppHome() {}

    /** The folder: the private one once ensure() moved there, else the external one (the private one with no external storage). */
    static File home(Context c) {
        File moved = chosen(c);
        if (moved != null) return moved;
        File f = c.getExternalFilesDir(null);
        return f != null ? f : c.getFilesDir();
    }

    /**
     * The folder the native side keeps the app's settings, the touch layout and the control profiles in
     * (android_main.cpp: launch.txt's settings=, else the app's folder): the screens that hand files to it (a profile's
     * .zip, the buttons' pictures) use this one. Only a test run started with its own launch.txt has a settings= line;
     * for the player it is home().
     */
    static File data(Context c) {
        File home = home(c);
        for (String line : read(new File(home, "launch.txt")).split("\r?\n")) {
            String l = line.trim();
            if (l.startsWith("settings=") && l.length() > 9) return new File(l.substring(9).trim());
        }
        return home;
    }

    /** The external files folder, where game files may have been put by hand (data/): null when there is none. */
    static File external(Context c) { return c.getExternalFilesDir(null); }

    private static File chosen(Context c) {
        File mark = new File(c.getFilesDir(), MARK);
        if (!mark.isFile()) return null;
        String path = read(mark);
        return path.isEmpty() ? null : new File(path);
    }

    /** At the start, before anything is written (GameFolderActivity, and GameActivity for a test run started with adb). */
    static synchronized void ensure(Context c) {
        if (chosen(c) != null) return;
        File ext = c.getExternalFilesDir(null);
        if (ext == null) return;  // (no external storage at this moment: the private folder for this run, nothing decided)
        int err = probe(ext);
        if (err == 0) {
            repair(ext, 0, new int[] {0}, DEPTH);
            return;
        }
        if (err != OsConstants.EACCES && err != OsConstants.EPERM) {
            Log.w(TAG, "home: " + ext + " can't be written (" + OsConstants.errnoName(err) + "): left as it is");
            return;
        }
        File own = c.getFilesDir();
        Log.w(TAG, "home: " + ext + " belongs to another app (" + OsConstants.errnoName(err) + "): the private folder " + own + " is used");
        // (only what is the app's: its small files at the top and the folders it writes in. A player's folders there - the
        // game's files, a backup - and big files stay where they are: copying them would take minutes for nothing)
        int[] count = {0};
        File[] kids = ext.listFiles();
        if (kids != null)
            for (File k : kids)
                if (!skipped(k.getName()) && (k.isDirectory() ? owned(k.getName()) : k.isFile() && k.length() <= TOP_FILE_MAX))
                    copyTree(k, new File(own, k.getName()), count);
        writeText(new File(own, MOVED), ext.getAbsolutePath());
        writeText(new File(own, MARK), own.getAbsolutePath());
        Log.i(TAG, "home: " + count[0] + " file(s) copied from " + ext);
    }

    /** Once after a move: the old folder (shown to the player), else null. The note is gone afterwards. */
    static String movedNotice(Context c) {
        File f = new File(c.getFilesDir(), MOVED);
        if (!f.isFile()) return null;
        String old = read(f);
        f.delete();
        return old.isEmpty() ? "Android/data/" + c.getPackageName() : old;
    }

    private static boolean skipped(String name) {
        for (String s : SKIP) if (s.equals(name)) return true;
        return name.startsWith(".") || name.endsWith(".tmp");
    }

    /** 0: a new file can be made and deleted in dir; else the errno that stopped it. */
    static int probe(File dir) {
        File p = new File(dir, ".mh4u-probe-" + android.os.Process.myPid());
        try {
            FileDescriptor fd = Os.open(p.getAbsolutePath(), OsConstants.O_CREAT | OsConstants.O_EXCL | OsConstants.O_WRONLY, 0600);
            Os.close(fd);
            Os.remove(p.getAbsolutePath());
            return 0;
        } catch (ErrnoException e) {
            p.delete();
            return e.errno;
        }
    }

    // (the folders the app itself writes in: only these are repaired, with the files at the top. Anything else a player or
    // adb put there - a backup, a test folder - is never touched)
    private static final String[] OWNED = {"user", "save_import", "save_backups"};
    // (the app's own files at the top are small: settings, notes, the log; a bigger one there is a player's)
    private static final long TOP_FILE_MAX = 4L << 20;

    private static boolean owned(String name) {
        for (String s : OWNED) if (s.equals(name)) return true;
        return false;
    }

    // (how deep the repair looks: a few levels of the app's folders; the save's tree, user/sdmc/Nintendo 3DS/<id0>/<id1>/
    // extdata/00000000/<id>/user/system, all the way down: a save a file manager put there is what most needs it)
    private static final int DEPTH = 5, SAVES_DEPTH = 12;
    // (a folder's copy before it takes the folder's place: a name of its own, never ".mine.tmp" - a file's - nor ".other-app-")
    private static final String DIR_COPY = ".mine-dir.tmp";

    /** What another app made in the folder becomes the app's again (see above); a few levels, a few thousand files. */
    private static void repair(File dir, int depth, int[] seen, int limit) {
        File[] kids = dir.listFiles();
        if (kids == null || depth > limit) return;
        // (the save's tree first: the few thousand files looked at never run out on a big mods folder before it)
        java.util.Arrays.sort(kids, (a, b) -> Boolean.compare(!a.getName().equals("sdmc"), !b.getName().equals("sdmc")));
        String stamp = null;
        for (File k : kids) {
            if (++seen[0] > 4000) return;
            String name = k.getName();
            if (name.endsWith(".other-app.tmp") || name.endsWith(".mine.tmp")) {
                // (a replacement cut short, the name left empty: a whole file back under it, the app's own copy first. The
                // original is moved aside only once the copy is whole; a copy with no original beside it was cut short)
                String base = name.substring(0, name.lastIndexOf('.', name.length() - 5));
                File was = new File(dir, base), mine = new File(dir, base + ".mine.tmp"), theirs = new File(dir, base + ".other-app.tmp");
                File back = mine.isFile() ? mine : theirs;
                if (!was.exists() && theirs.isFile() && back.renameTo(was)) Log.w(TAG, "home: " + was + " put back from " + back.getName());
                continue;
            }
            if (name.endsWith(DIR_COPY)) {
                // (a folder's copy: whole once the original went aside, so with the name left empty it takes it; else it was
                // cut short, and the next copy starts again)
                File was = new File(dir, name.substring(0, name.length() - DIR_COPY.length()));
                boolean aside = false;
                for (File s : kids) aside |= s.getName().startsWith(was.getName() + ".other-app-");
                if (was.exists()) deleteTree(k);
                else if (aside && k.renameTo(was)) Log.w(TAG, "home: " + was + " put back from " + name);
                continue;
            }
            if (name.contains(".other-app-") || name.endsWith(".tmp")) continue;
            if (depth == 0 && k.isDirectory() && !owned(k.getName())) continue;
            if (k.isDirectory()) {
                int err = probe(k);
                if (err == OsConstants.EACCES || err == OsConstants.EPERM) {
                    // (copied whole first, beside it; only then the original moved aside and the copy put in its place: a start
                    // cut short, a file that can't be read or written, and the folder stays as it was, never half there. The
                    // original is kept aside: nothing of it is deleted)
                    File copy = new File(dir, name + DIR_COPY);
                    deleteTree(copy);
                    int[] n = {0};
                    if (!copyTree(k, copy, n)) {
                        deleteTree(copy);
                        Log.w(TAG, "home: " + k + " belongs to another app and can't be copied whole: left as it is");
                        continue;
                    }
                    if (stamp == null) stamp = new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.US).format(new Date());
                    File aside = new File(dir, name + ".other-app-" + stamp);
                    if (!k.renameTo(aside)) {
                        deleteTree(copy);
                        Log.w(TAG, "home: " + k + " belongs to another app and can't be moved aside");
                    } else if (copy.renameTo(k)) {
                        Log.w(TAG, "home: " + k + " belonged to another app: made again (" + n[0] + " file(s)); the old one is " + aside.getName());
                    } else if (aside.renameTo(k)) {
                        deleteTree(copy);
                        Log.w(TAG, "home: " + k + " belongs to another app: its copy couldn't take its place, so it stays as it was");
                    } else {
                        Log.e(TAG, "home: " + k + ": neither its copy (" + copy.getName() + ") nor the original (" + aside.getName()
                                + ") could take the name; the next start puts the copy there");
                    }
                } else {
                    repair(k, depth + 1, seen, depth == 1 && name.equals("sdmc") ? SAVES_DEPTH : limit);
                }
            } else if (depth == 0 && k.length() > TOP_FILE_MAX) {
                continue;  // (a big file at the top is a player's - a game's dump, a code library -: read, never replaced)
            } else if (!k.canWrite() && k.canRead()) {
                // (the copy made, the original moved aside, the copy put in its place, and only then the original deleted:
                // whatever fails, a whole file keeps the name, or the copy and the original both stay beside it for the next
                // start. Never the only copy deleted: such a file can be the save)
                File tmp = new File(dir, name + ".mine.tmp"), aside = new File(dir, name + ".other-app.tmp");
                boolean whole = true;  // (the name holds a whole file: the original, or the app's copy)
                try {
                    copy(k, tmp);
                    if (!k.renameTo(aside)) throw new IOException("can't move it aside");
                    whole = tmp.renameTo(k);
                    if (!whole) {
                        whole = aside.renameTo(k);
                        if (whole) throw new IOException("can't put the copy in its place (the original stays)");
                        // (neither takes the name back: the copy is copied under it, or this start's game finds no file there
                        // and may make a new one, which the next start would not replace)
                        String both = "the original is " + aside.getName() + ", the copy " + tmp.getName();
                        if (k.exists()) throw new IOException("can't put the copy in its place, something else took the name: " + both);
                        try {
                            copy(tmp, k);
                        } catch (IOException e) {
                            k.delete();  // (never a copy cut short under the name: the next start puts a whole one back)
                            throw new IOException("can't put the copy in its place (" + e.getMessage() + "): " + both);
                        }
                        whole = true;
                        Log.w(TAG, "home: " + k + ": the copy couldn't be renamed, so it was copied under the name");
                        if (!tmp.delete()) Log.w(TAG, "home: " + tmp + " couldn't be deleted");
                    }
                    if (!aside.delete()) Log.w(TAG, "home: " + aside + " (the other app's original) couldn't be deleted");
                    Log.w(TAG, "home: " + k + " belonged to another app: replaced by the app's own copy");
                } catch (IOException e) {
                    if (whole) tmp.delete();  // (only with a whole file under the name: never the only copy left)
                    Log.w(TAG, "home: " + k + " belongs to another app: " + e.getMessage());
                }
            }
        }
    }

    /** from into to, what is not there yet; false when something of it couldn't be copied (it can't be read, or written). */
    private static boolean copyTree(File from, File to, int[] count) {
        if (from.isDirectory() && from.getName().equals("cache")) return true;  // (user/cache: the pipelines, made again)
        if (from.isDirectory()) {
            to.mkdirs();
            File[] list = from.listFiles();
            if (list == null || !to.isDirectory()) {
                Log.w(TAG, "home: copying " + from + ": " + (list == null ? "it can't be read" : "the copy's folder can't be made"));
                return false;
            }
            boolean whole = true;
            for (File f : list) whole &= copyTree(f, new File(to, f.getName()), count);
            return whole;
        }
        if (to.exists()) return true;
        if (!from.canRead()) {
            Log.w(TAG, "home: copying " + from + ": it can't be read");
            return false;
        }
        // (through a temporary file: a copy cut short - the app closed meanwhile - is never taken for a whole one by the
        // next start, which skips what is there)
        File tmp = new File(to.getParentFile(), to.getName() + ".copy.tmp");
        try {
            copy(from, tmp);
            if (!tmp.renameTo(to)) throw new IOException("can't rename " + tmp.getName());
            count[0]++;
            return true;
        } catch (IOException e) {
            tmp.delete();
            Log.w(TAG, "home: copying " + from + ": " + e.getMessage());
            return false;
        }
    }

    private static void deleteTree(File f) {
        File[] list = f.listFiles();
        if (list != null) for (File k : list) deleteTree(k);
        f.delete();
    }

    static void copy(File from, File to) throws IOException {
        try (FileInputStream in = new FileInputStream(from); FileOutputStream out = new FileOutputStream(to)) {
            byte[] buf = new byte[1 << 16];
            for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            out.getFD().sync();
        }
        if (to.length() != from.length()) throw new IOException("short copy");
    }

    /**
     * Writes a small text file of the app's: a temporary file renamed over it, and if the old file is another app's
     * (it can't be replaced), deleted first and written again. Throws when it can't be written at all.
     */
    static void write(File f, String text) throws IOException {
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        File tmp = new File(f.getParentFile(), f.getName() + ".tmp");
        try {
            try (FileOutputStream out = new FileOutputStream(tmp)) {
                out.write(bytes);
                out.getFD().sync();
            }
            if (tmp.renameTo(f)) return;
            if (f.delete() && tmp.renameTo(f)) return;
            throw new IOException("can't replace " + f.getName());
        } catch (IOException e) {
            tmp.delete();
            // (the folder can't take a new file: the old one written in place, if it can be)
            try (FileOutputStream out = new FileOutputStream(f)) {
                out.write(bytes);
            } catch (IOException e2) {
                throw e;
            }
        }
    }

    /** write(), with no exception: false when it couldn't. */
    static boolean writeText(File f, String text) {
        try {
            write(f, text);
            return true;
        } catch (IOException e) {
            Log.e(TAG, "writing " + f + ": " + e);
            return false;
        }
    }

    /** A small text file, trimmed: "" when it can't be read. */
    static String read(File f) {
        try (FileInputStream in = new FileInputStream(f)) {
            byte[] b = new byte[8192];
            int n = 0;
            for (int k; n < b.length && (k = in.read(b, n, b.length - n)) > 0; ) n += k;
            return new String(b, 0, n, StandardCharsets.UTF_8).trim();
        } catch (IOException e) {
            return "";
        }
    }
}
