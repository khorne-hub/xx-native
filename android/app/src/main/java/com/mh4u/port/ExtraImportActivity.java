package com.mh4u.port;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;

/**
 * Settings -> Import DLC and event quests (S37): the player's own event quests, from a folder they choose. MHGU for
 * Android has the same screen, name and texts (its event quests come in a save instead).
 *
 * MH3U keeps the quests its DLC menu downloaded (the event quests, from the game maker's server, closed now) in its extra
 * data (extdata/00000000/00000AE4/user/: Game.EXT_ID), as the files quest1 to quest4 (167,936 bytes each in the USA
 * game; the game's table of its files, 0x00c1bcd0: user1-3, system, card1-3, cardbox, quest1-4); the guild cards
 * (card*, cardbox) are there too, and stay as they are: only quest files are copied. (MH4U's were quest1 to quest5 in
 * 00001263.) They come from the player's own copy: an
 * emulator's user folder (Azahar, Citra: its sdmc tree), a Checkpoint or JKSM extdata backup (the files themselves), or
 * any folder holding them. The app includes none and downloads none.
 *
 * As an imported save, nothing is written while the game runs (it may read or write its extra data at any moment): the
 * files are checked and copied into save_import_extra/<title>/, then the app restarts, and GameActivity applies them
 * before the game starts (applyPending): the quest files they replace go to save_backups/<date>-dlc first.
 *
 * DLC titles (MH4U's 1.0.1, DlcImport; MH3U has no add-on content title, its DLC is the quests above, so none is looked
 * for: MH3U_DLC_TITLES): the add-on content the player installed in Azahar (its user or sdmc folder, or the
 * title folder itself) or a decrypted .cia of their own, in the same folder chosen. They are checked as the runtime
 * reads them and copied into the game's own folder (user/sdmc/.../title/0004008c/<low>/) before the restart: the
 * runtime looks titles up when the game starts and reads them only when the game asks, never writes them.
 *
 * XX and Generations have no quest files: what their DLC menu downloaded (the event quests, the Palicoes and item packs
 * for download) is kept inside the save, in one part of the extra data's system file that its three hunters share (as
 * MHGU's, the same format): the downloads part, from the offset the file's header gives at 0xc to the first hunter's
 * slot (at 0x10), XX 0xb280-0x126474 (1,159,668 bytes), Generations 0xa447-0x10da1c (1,062,357). A save that never
 * downloaded anything has it all zero. So this screen brings that part alone from another save of the same game, the
 * player's own (their console's backup, an emulator's, an export), into this one when it has none of its own, as the
 * MHGU port's bonus content does: the hunters and everything else stay as they are (QUEST_FILES: the MH3U screen
 * below is kept, unused). Staged in save_import_extra/<title>/downloads.bin, applied by the start gate before the game
 * reads its save (applyPending): the extra data is copied to save_backups/<date>-dlc first, then system (and
 * system_backup, when it has no downloads either) take the part, each through a copy renamed into place.
 */
public class ExtraImportActivity extends Activity {
    private static final String TAG = "MHXX";
    private static final Pattern QUEST = Pattern.compile("quest[0-9]{1,2}");
    private static final long MAX_SIZE = 1 << 20;  // (a quest file is 167,936 bytes in MH3U, 328,704 in MH4U)
    /** MH3U's DLC is its downloaded quests alone: no add-on content title to import (DlcImport stays MH4U's). */
    private static final boolean MH3U_DLC_TITLES = false;
    /** The event quests as files of the extra data (MH3U's quest1-4): false, XX and Generations keep them in the save. */
    private static final boolean QUEST_FILES = false;
    /**
     * Each game's save: its format word (the system file's first u32) and its downloads part (the header's 0xc and 0x10),
     * the same in every save of the game (XX 1.0 and 1.4 alike: docs/xx-gu-saves.md; Generations: the runner's saves).
     */
    private static final long XX_FORMAT = 0xc6, GEN_FORMAT = 0x5b;
    private static final long[] XX_DOWNLOADS = {0xb280, 0x126474}, GEN_DOWNLOADS = {0xa447, 0x10da1c};

    private boolean es;
    private TextView status;
    private Button main, leave;
    private Found found;  // what the folder chosen holds (null: none chosen yet)
    private Donor donor;  // (XX, Generations) the save whose downloads come in (null: none chosen yet)

    static File home(Context c) { return AppHome.home(c); }
    private static File stagedDir(Context c) { return new File(home(c), "save_import_extra"); }

    /** The quest files and DLC titles of a folder chosen, and which game they are for. */
    private static final class Found {
        List<File> quests = new ArrayList<>();
        String title;  // Game.TITLE_LOW (000ae400, the USA game); null: the path doesn't say
        File from;
        List<DlcImport.Title> dlc = new ArrayList<>();
    }

    /** (XX, Generations) A save of the player's that may give its downloads: its system file and what it holds. */
    private static final class Donor {
        File system;
        Game.Profile game;
        boolean downloads;  // its downloads part holds something
        long time;
        String where;       // "Checkpoint", "Azahar"... or its folder, for the player
    }

    // ---- applying an import before the game starts (SaveFolderActivity.gate; GameActivity.onCreate for a test run)
    /**
     * What was staged goes into the save in use, once: XX's and Generations' downloads part (applyDownloads), else MH3U's
     * quest files (applyQuestFiles). The notice for the gate ({title, text}), or null when nothing was staged or there is
     * nothing to say.
     */
    static String[] applyPending(Context c) {
        File staged = stagedDir(c), ready = new File(staged, "ready");
        if (!ready.exists()) return null;
        if (QUEST_FILES) {
            applyQuestFiles(c);
            return null;
        }
        return applyDownloads(c);
    }

    /** A save's downloads part ({start, end}) by its system file's game, or null when its header isn't that game's. */
    static long[] downloadsRange(File system, Game.Profile p) {
        if (p == null || system.length() != p.systemSize) return null;
        long[] want = p == Game.XX ? XX_DOWNLOADS : p == Game.GEN ? GEN_DOWNLOADS : null;
        if (want == null) return null;
        byte[] h = new byte[0x14];
        try (RandomAccessFile f = new RandomAccessFile(system, "r")) {
            f.readFully(h);
        } catch (IOException e) {
            return null;
        }
        long format = le32(h, 0), shared = le32(h, 8), start = le32(h, 0xc), end = le32(h, 0x10);
        if (format != (p == Game.XX ? XX_FORMAT : GEN_FORMAT) || shared != 0x1c || start != want[0] || end != want[1]) return null;
        return want;
    }

    private static long le32(byte[] b, int o) {
        return (b[o] & 0xFFL) | (b[o + 1] & 0xFFL) << 8 | (b[o + 2] & 0xFFL) << 16 | (b[o + 3] & 0xFFL) << 24;
    }

    /** The bytes [range) of a file. */
    static byte[] part(File f, long[] range) throws IOException {
        byte[] b = new byte[(int) (range[1] - range[0])];
        try (RandomAccessFile r = new RandomAccessFile(f, "r")) {
            r.seek(range[0]);
            r.readFully(b);
        }
        return b;
    }

    static boolean empty(byte[] b) {
        for (byte x : b) if (x != 0) return false;
        return true;
    }

    /** `bytes` at `at` of f, through a copy renamed into place: f is never half written. */
    private static void patch(File f, long at, byte[] bytes) throws IOException {
        File tmp = new File(f.getParentFile(), f.getName() + ".mh4u-copy");
        tmp.delete();
        AppHome.copy(f, tmp);
        try (RandomAccessFile r = new RandomAccessFile(tmp, "rw")) {
            if (r.length() != f.length()) throw new IOException("couldn't copy " + f.getName());
            r.seek(at);
            r.write(bytes);
            r.getFD().sync();
        }
        if (!tmp.renameTo(f) && !(f.delete() && tmp.renameTo(f))) {
            tmp.delete();
            throw new IOException("couldn't replace " + f);
        }
    }

    /**
     * The downloads part staged in save_import_extra/<title>/downloads.bin into that game's save, in the save folder in
     * use, when its system file is whole and its own part is empty: the extra data whole is copied to
     * save_backups/<date>-dlc first; then system, and system_backup when whole and empty too (a backup with downloads of
     * its own is left as it is). Tried once; nothing changes if a check fails.
     */
    private static String[] applyDownloads(Context c) {
        File staged = stagedDir(c);
        boolean es = Look.es();
        String where = AppHome.read(new File(staged, "from.txt")).trim();
        Game.Profile done = null;
        File keep = null;
        String error = null;
        try {
            File root = SaveFolder.active(c);
            for (String t : SaveFolder.TITLES) {
                File staging = new File(staged, t + "/downloads.bin");
                if (!staging.isFile()) continue;
                Game.Profile p = SaveFolder.profile(t);
                long[] range = p == Game.XX ? XX_DOWNLOADS : GEN_DOWNLOADS;
                byte[] bytes = new byte[(int) staging.length()];
                try (RandomAccessFile r = new RandomAccessFile(staging, "r")) {
                    r.readFully(bytes);
                }
                if (bytes.length != range[1] - range[0] || empty(bytes))
                    throw new IOException(es ? "la copia preparada no está entera" : "the staged copy isn't whole");
                File user = SaveFolder.dataDir(root, t), system = new File(user, "system");
                if (downloadsRange(system, p) == null)
                    throw new IOException(es ? "tu partida de " + p.shortName + " no está, o no está entera" : "your " + p.shortName + " save isn't there, or isn't whole");
                if (!empty(part(system, range)))
                    throw new IOException(es ? "tu partida ya tiene descargas propias" : "your save already has downloads of its own");
                keep = SaveFolder.backup(c, root, "dlc");
                patch(system, range[0], bytes);
                File backup = new File(user, "system_backup");
                if (downloadsRange(backup, p) != null && empty(part(backup, range))) patch(backup, range[0], bytes);
                Log.i(TAG, "dlc import: the downloads part (" + bytes.length + " bytes) from " + where + " into " + system
                           + ", the save kept in " + keep);
                done = p;
            }
            if (done == null) throw new IOException(es ? "no había nada preparado" : "nothing was staged");
        } catch (IOException e) {
            error = e.getMessage();
            Log.e(TAG, "dlc import: NOT applied, the save stays as it was: " + error);
        }
        SaveFolder.deleteTree(staged);
        if (error != null)
            return new String[] {es ? "NO SE IMPORTARON LAS MISIONES DE EVENTO" : "THE EVENT QUESTS WEREN'T IMPORTED",
                    (es ? "No se pudieron traer: " : "They couldn't be brought in: ") + error + ".\n\n"
                    + (es ? "Tu partida quedó como estaba." : "Your save is as it was.")};
        String from = where.isEmpty() ? "" : (es ? " de " : " from ") + where;
        return new String[] {es ? "MISIONES DE EVENTO IMPORTADAS" : "EVENT QUESTS IMPORTED",
                (es ? "Lo que bajó el menú DLC del juego en la partida" + from + " (las misiones de evento, y los Felyne y packs de "
                      + "objetos para descargar) ya está en tu partida de " + done.shortName + ". Tus cazadores y todo lo demás "
                      + "quedaron como estaban."
                    : "What the game's DLC menu downloaded in the save" + from + " (the event quests, and the Palicoes and item "
                      + "packs for download) is in your " + done.shortName + " save now. Your hunters and everything else are as "
                      + "they were.")
                + (keep == null ? "" : es ? "\n\nLa partida que tenías quedó guardada en save_backups/" + keep.getName() + "."
                                          : "\n\nThe save you had is kept in save_backups/" + keep.getName() + ".")};
    }

    /**
     * MH3U: the quest files staged in save_import_extra/<title>/ go into that game's extra data, in the save folder in
     * use: the ones of the same names that were there are copied to save_backups/<date>-dlc first; the other files (the
     * guild cards, the Palico) are not touched. If anything fails, what is staged stays and the next start tries again.
     */
    private static void applyQuestFiles(Context c) {
        File staged = stagedDir(c);
        try {
            int copied = 0;
            for (String t : SaveFolder.TITLES) {
                File[] files = new File(staged, t).listFiles(f -> f.isFile() && QUEST.matcher(f.getName()).matches());
                if (files == null || files.length == 0) continue;
                File user = new File(SaveFolder.extDir(SaveFolder.active(c), t), "user");
                if (!user.isDirectory()) throw new IOException("no extra data at " + user);
                File keep = null;
                for (File f : files) {
                    File old = new File(user, f.getName());
                    if (!old.isFile()) continue;
                    if (keep == null) {
                        String stamp = new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.US).format(new Date());
                        keep = new File(SaveFolder.backups(c), stamp + "-dlc/" + t + "/extdata/user");
                    }
                    SaveFolder.copyChecked(old, new File(keep, f.getName()));
                }
                for (File f : files) {
                    SaveFolder.copyChecked(f, new File(user, f.getName()));
                    copied++;
                }
                Log.i(TAG, "dlc import: " + files.length + " quest files into " + user + (keep != null ? ", the old ones in " + keep : ""));
            }
            if (copied == 0) throw new IOException("nothing staged");
            SaveActivity.deleteTree(staged);
        } catch (IOException e) {
            Log.e(TAG, "dlc import: " + e.getMessage());
        }
    }

    // ---- the screen
    private LinearLayout column(String title, String body, boolean framed) {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        if (framed) {
            c.setBackground(Look.plate(this, Look.PANEL, 6));
            c.setPadding(Look.dp(this, 14), Look.dp(this, 10), Look.dp(this, 14), Look.dp(this, 10));
        } else {
            c.setPadding(Look.dp(this, 18), 0, 0, 0);
        }
        c.addView(Look.text(this, title, 13, Look.GOLD, true));
        TextView t = Look.text(this, body, 13, Look.TEXT, false);
        t.setPadding(0, Look.dp(this, 4), 0, 0);
        t.setLineSpacing(Look.dp(this, 1), 1);
        c.addView(t);
        return c;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        es = Look.es();
        int pad = Look.dp(this, 14);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(pad * 2, Look.dp(this, 8), pad * 2, Look.dp(this, 6));

        TextView title = Look.text(this, es ? "IMPORTAR MISIONES DE EVENTO (DLC)" : "IMPORT EVENT QUESTS (DLC)", 20, Look.GOLD, true);
        title.setGravity(Gravity.CENTER);
        page.addView(title);
        TextView intro = Look.text(this, QUEST_FILES
                ? (es ? "Trae las misiones de evento que ya bajaste con el menú DLC del juego, de un emulador o de una copia de tu consola."
                      : "Bring the event quests you already downloaded with the game's DLC menu, from an emulator or a backup of your console.")
                : (es ? "Trae a tu partida las misiones de evento que ya bajaste con el menú DLC del juego, desde otra partida tuya de " + Game.SHORT + ": la de una copia de tu consola o de un emulador."
                      : "Bring into your save the event quests you already downloaded with the game's DLC menu, from another " + Game.SHORT + " save of yours: a backup of your console's or an emulator's."),
                14, Look.TEXT, false);
        intro.setGravity(Gravity.CENTER);
        intro.setPadding(0, Look.dp(this, 2), 0, Look.dp(this, 8));
        page.addView(intro);

        LinearLayout columns = new LinearLayout(this);
        columns.setOrientation(LinearLayout.HORIZONTAL);
        columns.addView(column(es ? "QUÉ CARPETA ELEGIR" : "WHICH FOLDER TO CHOOSE", !QUEST_FILES ? (es
                ? "Las misiones de evento están dentro de una partida (su archivo system), con lo demás que bajó el menú DLC.\n"
                  + "• Checkpoint o JKSM: la copia de los datos extra (extdata) de tu consola.\n"
                  + "• Azahar o Citra: la carpeta del emulador, la que tiene sdmc.\n"
                  + "• Una partida exportada con esta app en otro aparato.\n"
                  + "• Si viene en un .zip, descomprímelo antes."
                : "The event quests are inside a save (its system file), with the rest the DLC menu downloaded.\n"
                  + "• Checkpoint or JKSM: your console's backup of the extra data (extdata).\n"
                  + "• Azahar or Citra: the emulator's folder, the one with sdmc.\n"
                  + "• A save exported with this app on another device.\n"
                  + "• If it comes in a .zip, unzip it first.") : es
                ? "Las misiones de evento son los archivos quest1 a quest4 de los datos extra del juego (00000AE4).\n"
                  + "• Azahar o Citra: la carpeta del emulador, la que tiene sdmc.\n"
                  + "• Checkpoint o JKSM: la copia de los datos extra (extdata).\n"
                  + "• Si vienen en un .zip, descomprímelo antes."
                : "The event quests are the files quest1 to quest4 of the game's extra data (00000AE4).\n"
                  + "• Azahar or Citra: the emulator's folder, the one with sdmc.\n"
                  + "• Checkpoint or JKSM: the backup of the extra data (extdata).\n"
                  + "• If they come in a .zip, unzip it first.", true),
                new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        columns.addView(column(es ? "QUÉ VA A PASAR" : "WHAT WILL HAPPEN", !QUEST_FILES ? (es
                ? "• Solo entran las descargas: tus cazadores y todo lo demás de tu partida quedan como están.\n"
                  + "• Solo en una partida sin descargas propias: una que ya las tiene se queda con las suyas.\n"
                  + "• Antes, una copia de tu partida queda en save_backups.\n"
                  + "• El juego se reinicia: guarda antes lo que no quieras perder."
                : "• Only the downloads come in: your hunters and everything else in your save stay as they are.\n"
                  + "• Only into a save without downloads of its own: one that has them keeps its own.\n"
                  + "• A copy of your save goes to save_backups first.\n"
                  + "• The game restarts: save first if you have progress to keep.") : es
                ? "• Solo se copian los archivos de misiones: tus cazadores y tarjetas de gremio quedan como están.\n"
                  + "• Los archivos de misiones que se reemplazan quedan en una copia, en save_backups.\n"
                  + "• El juego se reinicia: guarda antes lo que no quieras perder."
                : "• Only the quest files are copied: your hunters and guild cards stay as they are.\n"
                  + "• The quest files they replace are kept in a copy, in save_backups.\n"
                  + "• The game restarts: save first if you have progress to keep.", false),
                new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        page.addView(columns);
        TextView own = Look.text(this, es ? "La app no incluye ni descarga misiones de evento: las traes tú, bajo tu responsabilidad."
                                          : "The app includes no event quests and downloads none: you bring your own, at your own risk.",
                12, Look.TEXT, false);
        own.setGravity(Gravity.CENTER);
        own.setAlpha(.75f);
        own.setPadding(0, Look.dp(this, 10), 0, 0);
        page.addView(own);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(page);
        LinearLayout whole = new LinearLayout(this);
        whole.setOrientation(LinearLayout.VERTICAL);
        whole.setBackgroundColor(Look.PAGE);
        whole.addView(scroll, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1));
        status = Look.text(this, "", 14, Look.GOLD, false);
        status.setGravity(Gravity.CENTER);
        status.setPadding(pad * 2, Look.dp(this, 4), pad * 2, Look.dp(this, 4));
        status.setVisibility(View.GONE);
        whole.addView(status);

        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        row.setPadding(0, 0, 0, Look.dp(this, 10));
        main = Look.button(this, es ? "Elegir carpeta" : "Choose a folder", true);
        main.setOnClickListener(v -> {
            if (!QUEST_FILES) { if (donor != null) stageDownloads(); else browse(); }
            else if (found != null) confirm();
            else browse();
        });
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, Look.dp(this, 46));
        size.setMargins(Look.dp(this, 8), 0, Look.dp(this, 8), 0);
        row.addView(main, size);
        leave = Look.button(this, es ? "Cancelar" : "Cancel", false);
        leave.setOnClickListener(v -> finish());
        LinearLayout.LayoutParams size2 = new LinearLayout.LayoutParams(Look.dp(this, 120), Look.dp(this, 46));
        size2.setMargins(Look.dp(this, 8), 0, Look.dp(this, 8), 0);
        row.addView(leave, size2);
        whole.addView(row);
        whole.setOnApplyWindowInsetsListener((v, insets) -> {  // (the buttons stay above the system's bar)
            v.setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(), insets.getSystemWindowInsetRight(),
                    insets.getSystemWindowInsetBottom());
            return insets;
        });
        setContentView(whole);
        main.requestFocus();  // (a controller: A presses it)
    }

    // ---- XX and Generations: the downloads of another save of the player's
    /** The saves (their whole system files) in dir or below it: an emulator's tree, a backup tool's folders, at most budget folders. */
    private static void saves(File dir, int depth, List<File> out, int[] budget) {
        if (depth > 9 || --budget[0] < 0 || out.size() > 40) return;
        File system = new File(dir, "system");
        if (system.isFile() && Game.bySystemSize(system.length()) != null) {
            out.add(system);
            return;
        }
        File[] kids = dir.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));
        if (kids == null) return;
        for (File k : kids) {
            String n = k.getName();
            if (n.equals("content") || n.equals("cache") || n.equals("shaders") || n.equals("title")) continue;  // (an emulator's games and caches)
            saves(k, depth + 1, out, budget);
        }
    }

    /** A save the game itself uses (its own folder, or the save folder chosen): not one to bring downloads from. */
    private boolean inUse(File f) {
        String p = f.getAbsolutePath();
        return p.startsWith(home(this).getAbsolutePath() + "/") || p.startsWith(SaveFolder.active(this).getAbsolutePath() + "/");
    }

    /** "Checkpoint", "Azahar"..., else the folder the player would know it by (the one that holds sdmc, else the save's own). */
    private static String where(File system) {
        String p = system.getAbsolutePath(), low = p.toLowerCase(Locale.ROOT);
        if (low.contains("citra")) return "Citra";
        if (low.contains("azahar")) return "Azahar";
        if (low.contains("/checkpoint/")) return "Checkpoint";
        if (low.contains("/jksm/")) return "JKSM";
        String root = Environment.getExternalStorageDirectory().getAbsolutePath();
        int cut = p.indexOf("/sdmc/");
        String place = cut > 0 ? p.substring(0, cut) : system.getParent();
        return place.startsWith(root + "/") ? place.substring(root.length() + 1) : new File(place).getName();
    }

    /** The donor in a folder chosen and why it can't give (null: it can): of the game the app runs, with downloads. */
    private void checkDownloads(File dir) {
        donor = null;
        main.setEnabled(false);
        leave.setEnabled(false);
        say(es ? "Buscando partidas en esa carpeta..." : "Looking for saves in that folder...", false);
        new Thread(() -> {
            Game.Profile mine = SaveFolder.profile(SaveFolder.gameTitle(this));
            List<File> found = new ArrayList<>();
            saves(dir, 0, found, new int[] {4000});
            Donor best = null;
            boolean other = false, used = false, none = false;
            for (File system : found) {
                Game.Profile p = Game.bySystemSize(system.length());
                if (p != mine) { other = true; continue; }
                if (inUse(system)) { used = true; continue; }
                long[] range = downloadsRange(system, p);
                if (range == null) continue;
                Donor d = new Donor();
                d.system = system;
                d.game = p;
                d.time = system.lastModified();
                d.where = where(system);
                try {
                    d.downloads = !empty(part(system, range));
                } catch (IOException e) {
                    continue;
                }
                if (!d.downloads) { none = true; continue; }
                if (best == null || d.time > best.time) best = d;
            }
            String why = null;
            if (best == null)
                why = none ? (es ? "Esa partida de " + mine.shortName + " no tiene descargas: nunca bajó misiones de evento con el menú DLC del juego. No se cambió nada."
                                 : "That " + mine.shortName + " save has no downloads: it never got event quests through the game's DLC menu. Nothing was changed.")
                    : used ? (es ? "Esa es la partida que el juego usa ahora." : "That is the save the game uses now.")
                    : other ? (es ? "Esa partida es de otro juego: solo sirve una de " + mine.shortName + ". No se cambió nada."
                                  : "That save is another game's: only a " + mine.shortName + " one works. Nothing was changed.")
                    : (es ? "En esa carpeta no hay una partida de " + mine.shortName + ". Elige la que tiene el archivo system (una copia de los datos extra de Checkpoint o JKSM), o la carpeta sdmc de tu emulador."
                          : "There is no " + mine.shortName + " save in that folder. Choose the one with the system file (a Checkpoint or JKSM extra data backup), or your emulator's sdmc folder.");
            else {
                File system = new File(SaveFolder.dataDir(SaveFolder.active(this), mine.titleLow), "system");
                long[] range = downloadsRange(system, mine);
                try {
                    if (range == null)
                        why = es ? "Todavía no tienes una partida de " + mine.shortName + ": empieza a jugar, crea tu cazador y guarda una vez, y vuelve a importarlas."
                                 : "You have no " + mine.shortName + " save yet: start playing, make your hunter and save once, then import them again.";
                    else if (!empty(part(system, range)))
                        why = es ? "Tu partida ya tiene descargas propias, y se queda con ellas: las de otra partida solo entran en una que no tiene. No se cambió nada."
                                 : "Your save already has downloads of its own, and keeps them: another save's only go into one that has none. Nothing was changed.";
                } catch (IOException e) {
                    why = es ? "No se pudo leer tu partida." : "Your save couldn't be read.";
                }
            }
            final Donor d = best;
            final String refusal = why;
            runOnUiThread(() -> {
                main.setEnabled(true);
                leave.setEnabled(true);
                if (refusal != null) {
                    Log.i(TAG, "dlc import: " + dir + ": " + refusal);
                    say(refusal, true);
                    main.setText(es ? "Elegir carpeta" : "Choose a folder");
                    return;
                }
                donor = d;
                Log.i(TAG, "dlc import: downloads found in " + d.system + " (" + d.where + ")");
                say((es ? "La partida de " + d.where + " (guardada el " + SaveFolder.when(d.time) + ") tiene descargas del menú DLC. Al continuar entran en tu partida y el juego se reinicia."
                        : "The save from " + d.where + " (saved " + SaveFolder.when(d.time) + ") has downloads from the DLC menu. Going on brings them into your save and restarts the game."), false);
                main.setText(es ? "Importar y reiniciar" : "Import and restart");
                main.requestFocus();
            });
        }).start();
    }

    /** The donor's downloads part into save_import_extra/<title>/, then the restart: the start gate applies it. */
    private void stageDownloads() {
        File staged = stagedDir(this);
        SaveActivity.deleteTree(staged);
        File to = new File(staged, donor.game.titleLow);
        try {
            long[] range = downloadsRange(donor.system, donor.game);
            if (range == null) throw new IOException("the save changed");
            byte[] bytes = part(donor.system, range);
            if (empty(bytes)) throw new IOException("no downloads");
            if (!to.isDirectory() && !to.mkdirs()) throw new IOException("couldn't make " + to);
            try (java.io.FileOutputStream out = new java.io.FileOutputStream(new File(to, "downloads.bin"))) {
                out.write(bytes);
                out.getFD().sync();
            }
            AppHome.writeText(new File(staged, "from.txt"), donor.where);
        } catch (IOException e) {
            SaveActivity.deleteTree(staged);
            Log.e(TAG, "dlc import: not staged: " + e.getMessage());
            say(es ? "No se pudo copiar. Copia esa partida a la memoria del teléfono y vuelve a intentarlo. No se cambió nada."
                   : "It couldn't be copied. Copy that save to the phone's storage and try again. Nothing was changed.", true);
            donor = null;
            main.setText(es ? "Elegir carpeta" : "Choose a folder");
            return;
        }
        SaveActivity.writeBytes(new File(staged, "ready"), new byte[0]);
        Log.i(TAG, "dlc import: the downloads of " + donor.system + " staged for " + donor.game.shortName);
        restartNow();
    }

    private void say(String s, boolean bad) {
        status.setTextColor(bad ? Look.ALERT : Look.GOLD);
        status.setText(s);
        status.setVisibility(View.VISIBLE);
    }

    private void browse() {
        if (Build.VERSION.SDK_INT >= 30 ? !Environment.isExternalStorageManager()
                : checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) != android.content.pm.PackageManager.PERMISSION_GRANTED) {
            say(es ? "El juego no tiene permiso para leer tus carpetas: elige otra vez la carpeta del juego en Ajustes para darlo."
                   : "The game has no permission to read your folders: choose the game folder again in Settings to give it.", true);
            return;
        }
        if (!QUEST_FILES) {
            FolderBrowser.open(this, null, es ? "ELIGE LA CARPETA DE LA PARTIDA CON TUS MISIONES DE EVENTO" : "CHOOSE THE FOLDER OF THE SAVE WITH YOUR EVENT QUESTS",
                    dir -> { File s = new File(dir, "system"); return s.isFile() && Game.bySystemSize(s.length()) != null; },
                    (dir, holds) -> holds ? (es ? "✓ Aquí hay una partida: elígela para ver si tiene misiones de evento." : "✓ There is a save here: choose it to see whether it has event quests.")
                                          : (es ? "Entra a la carpeta de la partida (la que tiene el archivo system) o elige la de tu emulador (la que tiene sdmc)."
                                                : "Go into the save's folder (the one with the system file) or choose your emulator's (the one with sdmc)."),
                    this::checkDownloads, null, false);
            return;
        }
        FolderBrowser.open(this, null, es ? "ELIGE LA CARPETA DE TUS MISIONES DE EVENTO" : "CHOOSE YOUR EVENT QUESTS' FOLDER",
                dir -> !questsIn(dir).isEmpty() || (MH3U_DLC_TITLES && DlcImport.holds(dir)),
                (dir, holds) -> holds ? (es ? "✓ Aquí hay misiones de evento." : "✓ There are event quests here.")
                                      : (es ? "Entra a la carpeta con quest1, quest2... o elige la de tu emulador (la que tiene sdmc)."
                                            : "Go into the folder with quest1, quest2... or choose your emulator's (the one with sdmc)."),
                this::check, null, false);
    }

    /** The quest files right in dir, or in its user/ (an extdata folder as the emulators keep it). */
    private static List<File> questsIn(File dir) {
        List<File> out = new ArrayList<>();
        for (File d : new File[] {dir, new File(dir, "user")}) {
            File[] files = d.listFiles(f -> f.isFile() && QUEST.matcher(f.getName().toLowerCase(Locale.ROOT)).matches());
            if (files != null && files.length > 0) {
                Arrays.sort(files);
                out.addAll(Arrays.asList(files));
                return out;
            }
        }
        return out;
    }

    /** The game an extra data folder's path says: its id, 00000AE4 (MH3U, USA); MH4U's (00001263, 00001261) too. */
    private static String titleOf(File dir) {
        for (File d = dir; d != null; d = d.getParentFile()) {
            String n = d.getName().toLowerCase(Locale.ROOT);
            if (n.equals(Game.EXT_ID.toLowerCase(Locale.ROOT)) || Game.backupFolder(n)) return Game.TITLE_LOW;
            if (n.equals("00001263") || n.contains("0x01263")) return "00126300";
            if (n.equals("00001261") || n.contains("0x01261")) return "00126100";
        }
        return null;
    }

    /**
     * The quests in a folder chosen: in it (or its user/), in an emulator's tree under it (sdmc/Nintendo 3DS/<id0>/<id1>/
     * extdata/00000000/<Game.EXT_ID>/user, as SaveActivity finds a save), or a couple of levels down (a Checkpoint backup's
     * folder of dates). null: none.
     */
    private static Found find(File dir, int depth) {
        if (dir == null || depth > 3) return null;
        List<File> here = questsIn(dir);
        if (!here.isEmpty()) {
            Found f = new Found();
            f.quests = here;
            f.from = here.get(0).getParentFile();
            f.title = titleOf(f.from);
            return f;
        }
        File n3ds = dir.getName().equals("Nintendo 3DS") ? dir : new File(dir, "Nintendo 3DS");
        if (!n3ds.isDirectory() && new File(dir, "sdmc/Nintendo 3DS").isDirectory()) n3ds = new File(dir, "sdmc/Nintendo 3DS");
        if (n3ds.isDirectory()) {
            Found best = null;
            File[] ids0 = n3ds.listFiles(File::isDirectory);
            if (ids0 != null)
                for (File id0 : ids0) {
                    File[] ids1 = id0.listFiles(File::isDirectory);
                    if (ids1 == null) continue;
                    for (File id1 : ids1)
                        for (String ext : new String[] {Game.EXT_ID}) {
                            Found f = find(new File(id1, "extdata/00000000/" + ext), 3);
                            if (f != null && (best == null || f.quests.size() > best.quests.size())) best = f;
                        }
                }
            if (best != null) return best;
        }
        if (depth >= 2) return null;
        File[] kids = dir.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));
        if (kids == null || kids.length > 40) return null;
        Arrays.sort(kids, (a, b) -> Long.compare(b.lastModified(), a.lastModified()));  // (a Checkpoint backup: the newest)
        for (File k : kids) {
            Found f = find(k, depth + 1);
            if (f != null) return f;
        }
        return null;
    }

    /** The game the player has: the game folder's (SaveFolder.gameTitle: else the one with a save, else the USA one). */
    private String playerTitle() {
        return SaveFolder.gameTitle(this);
    }

    private void check(File dir) {
        found = null;
        main.setEnabled(false);
        leave.setEnabled(false);
        say(es ? "Revisando la carpeta..." : "Checking the folder...", false);
        new Thread(() -> {
            Found q = find(dir, 0);
            List<DlcImport.Title> dlc = MH3U_DLC_TITLES ? DlcImport.find(dir) : new ArrayList<>();
            if (q == null && !dlc.isEmpty()) {
                q = new Found();
                q.from = dir;
            }
            if (q != null) q.dlc = dlc;
            final Found f = q;
            String wrong = problem(f);
            runOnUiThread(() -> {
                main.setEnabled(true);
                leave.setEnabled(true);
                if (wrong != null) {
                    say(wrong, true);
                    main.setText(es ? "Elegir carpeta" : "Choose a folder");
                    return;
                }
                found = f;
                String quests = f.quests.isEmpty() ? "" : es
                        ? f.quests.size() + (f.quests.size() == 1 ? " archivo de misiones encontrado" : " archivos de misiones encontrados") + " (" + names(f) + "). "
                        : f.quests.size() + (f.quests.size() == 1 ? " quest file found" : " quest files found") + " (" + names(f) + "). ";
                say(quests + dlcLine(f) + (es ? "Al continuar se copian y el juego se reinicia." : "Going on copies them and restarts the game."), false);
                main.setText(es ? "Importar y reiniciar" : "Import and restart");
                main.requestFocus();
            });
        }).start();
    }

    /** "DLC: 0004008C00126300 (135 contents, 12 MB). " or "". */
    private String dlcLine(Found f) {
        StringBuilder b = new StringBuilder();
        for (DlcImport.Title t : f.dlc) {
            b.append(b.length() > 0 ? ", " : "DLC: ").append(t.id()).append(" (")
             .append(t.readable).append(es ? " contenidos, " : " contents, ").append(Math.max(1, t.bytes >> 20)).append(" MB)");
        }
        return b.length() > 0 ? b.append(". ").toString() : "";
    }

    private static String names(Found f) {
        StringBuilder b = new StringBuilder();
        for (File q : f.quests) b.append(b.length() > 0 ? ", " : "").append(q.getName());
        return b.toString();
    }

    /** What is wrong with what the folder holds, or null. */
    private String problem(Found f) {
        if (f == null)
            return es ? "En esa carpeta no hay misiones de evento de " + Game.SHORT + ". Elige la que tiene quest1, quest2... o la de tu emulador (la que tiene sdmc)."
                      : "There are no " + Game.SHORT + " event quests in that folder. Choose the one with quest1, quest2... or your emulator's (the one with sdmc).";
        String mine = playerTitle();
        DlcImport check = new DlcImport(es);
        for (DlcImport.Title t : f.dlc) {
            check.check(t, mine);
            if (t.problem != null) return t.problem + (es ? " No se copió nada." : " Nothing was copied.");
            if (t.folder != null && t.folder.getAbsoluteFile().equals(DlcImport.target(SaveFolder.local(this), t).getAbsoluteFile()))
                return es ? "Ese es el DLC que el juego ya usa." : "That is the DLC the game already uses.";
        }
        long need = 0;
        for (DlcImport.Title t : f.dlc) need += t.bytes;
        if (need > 0 && SaveFolder.local(this).getUsableSpace() < need + (need >> 4) + (64 << 20))
            return es ? "No hay espacio para el DLC (" + (need >> 20) + " MB). Libera espacio y vuelve a intentarlo."
                      : "There is no room for the DLC (" + (need >> 20) + " MB). Free some space and try again.";
        if (f.quests.isEmpty()) return null;
        if (f.title != null && !f.title.equals(mine))
            return es ? "Esas misiones son de otro juego (" + (f.title.startsWith("0012") ? "MH4U" : f.title) + "): solo sirven las de " + Game.SHORT + "."
                      : "Those quests are another game's (" + (f.title.startsWith("0012") ? "MH4U" : f.title) + "): only " + Game.SHORT + "'s work.";
        for (File q : f.quests) {
            long n = q.length();
            if (n <= 0 || n > MAX_SIZE)
                return es ? q.getName() + " no parece un archivo de misiones (" + n + " bytes). No se copió nada."
                          : q.getName() + " doesn't look like a quest file (" + n + " bytes). Nothing was copied.";
            String p = q.getAbsolutePath(), own = home(this).getAbsolutePath(), save = SaveFolder.active(this).getAbsolutePath();
            if (p.startsWith(own + "/") || p.startsWith(save + "/"))
                return es ? "Esas son las misiones que el juego ya usa." : "Those are the quests the game already uses.";
        }
        if (!new File(SaveFolder.extDir(SaveFolder.active(this), mine), "user").isDirectory())
            return es ? "Todavía no hay datos extra del juego: empieza a jugar y guarda una vez, y vuelve a importarlas."
                      : "The game has no extra data yet: start playing and save once, then import them again.";
        return null;
    }

    private void confirm() {
        if (!found.dlc.isEmpty()) {
            main.setEnabled(false);
            leave.setEnabled(false);
            say(es ? "Copiando el DLC..." : "Copying the DLC...", false);
            final Found f = found;
            new Thread(() -> {
                try {
                    for (DlcImport.Title t : f.dlc) {
                        DlcImport.install(t, SaveFolder.local(this), (done, total) -> {
                            int pct = total > 0 ? (int) (done * 100 / total) : 100;
                            if (pct % 5 == 0) runOnUiThread(() -> say((es ? "Copiando el DLC... " : "Copying the DLC... ") + pct + " %", false));
                        });
                    }
                    runOnUiThread(this::stageQuestsAndRestart);
                } catch (java.io.IOException e) {
                    Log.e(TAG, "dlc import: " + e.getMessage());
                    runOnUiThread(() -> {
                        main.setEnabled(true);
                        leave.setEnabled(true);
                        found = null;
                        main.setText(es ? "Elegir carpeta" : "Choose a folder");
                        say(es ? "No se pudo copiar el DLC (" + e.getMessage() + "). No se cambió nada."
                               : "The DLC could not be copied (" + e.getMessage() + "). Nothing was changed.", true);
                    });
                }
            }).start();
            return;
        }
        stageQuestsAndRestart();
    }

    /** The quest files (if any) staged for GameActivity, then the restart. */
    private void stageQuestsAndRestart() {
        File staged = stagedDir(this);
        SaveActivity.deleteTree(staged);
        File to = new File(staged, playerTitle());
        try {
            for (File q : found.quests) SaveFolder.copyChecked(q, new File(to, q.getName().toLowerCase(Locale.ROOT)));
        } catch (IOException e) {
            SaveActivity.deleteTree(staged);
            Log.e(TAG, "dlc import: " + e.getMessage());
            boolean dlcIn = !found.dlc.isEmpty();
            say(es ? "No se pudieron copiar las misiones. Cópialas a la memoria del teléfono y vuelve a intentarlo. "
                     + (dlcIn ? "El DLC sí se copió: se usa desde el próximo inicio del juego." : "No se cambió nada.")
                   : "The quests could not be copied. Copy them to the phone's storage and try again. "
                     + (dlcIn ? "The DLC was copied: the game uses it from its next start." : "Nothing was changed."), true);
            found = null;
            main.setEnabled(true);
            leave.setEnabled(true);
            main.setText(es ? "Elegir carpeta" : "Choose a folder");
            return;
        }
        if (!found.quests.isEmpty()) {
            SaveActivity.writeBytes(new File(staged, "ready"), new byte[0]);
            Log.i(TAG, "dlc import: " + found.quests.size() + " quest files from " + found.from + " staged");
        }
        restartNow();
    }

    private void restartNow() {
        main.setEnabled(false);
        leave.setEnabled(false);
        say(es ? "Reiniciando..." : "Restarting...", false);
        // the game may hold its extra data open and write it at any moment: the files go in before it starts again
        Intent intent = new Intent(this, PhoenixActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        intent.putExtra(PhoenixActivity.EXTRA_PID, Process.myPid());
        startActivity(intent);
        new Handler(Looper.getMainLooper()).postDelayed(() -> Process.killProcess(Process.myPid()), 200);
    }
}
