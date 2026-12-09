package com.mh4u.port;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Process;
import android.provider.DocumentsContract;
import android.util.TypedValue;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * Settings -> Import save / Export save.
 *
 * XX and Generations keep their save in their extra data, not in a save archive of the title (SaveFolder's top):
 * extdata/00000000/00001971/user/ (XX) and 00001870/user/ (Generations), the files system (the save: the three
 * hunters, the guild cards, the downloaded event quests; XX's 4,726,152 bytes, Generations' 4,000,815, always) and
 * system_backup (the game's own second copy, the same size). Azahar and Citra keep them so, with the extra data's format
 * record (metadata), icon and boss/ beside user/; Checkpoint's and JKSM's extdata backups are user/'s files alone
 * (Checkpoint's folder: "0x01971 <name>", "0x01870 <name>"). A system file's size says its game.
 *
 * Import: the source is found by a search of the storage, or chosen with the folder browser: an emulator's whole user
 * folder, its sdmc folder or any folder inside it down to the save's own (extdata/.../user), a Checkpoint or JKSM
 * extdata backup (or the folder of its backups: the newest), an Export folder, a backup of this app (save_backups),
 * the files copied by hand (4u-native #16, B096). It is checked (system whole: its size is its game's; a folder that
 * names one game holding the other's is refused), copied into save_import/<the game's title>/extdata (an emulator's
 * extra data whole, else the save's files: the current extra data's format record, icon and other files stay with
 * them), then the app restarts. The start gate (SaveFolderActivity.gate, before the game) applies it (applyPending): a
 * copy of the current save goes to save_backups/<date>, then it is replaced whole (SaveFolder.copySave: staged, then
 * renamed into place), in the save folder when one is chosen, and a notice says what came in or why nothing changed.
 * A save of the other game (Generations while the app runs XX) goes to that game's extra data, and the notice says so.
 * save_import.txt keeps the last import's lines for Share log.
 * Export: a copy of the save in a folder the player chooses (the system's folder picker, as MHGU's SaveExportActivity):
 * a new folder "MHXX save <date>" in it, in Azahar's layout (sdmc/.../extdata/00000000/<id>/, each game's extra data
 * whole), for an emulator; its user/ is what Checkpoint and JKSM restore.
 */
public class SaveActivity extends Activity {
    static final String EXTRA_EXPORT = "export";
    private static final int PICK_FOLDER = 1;
    private static final String ZEROS = "00000000000000000000000000000000";
    private static final String[] SAVE_FILES = Game.SAVE_FILES;

    private boolean es, export;
    private TextView status;
    private Button exportButton;
    private LinearLayout list;
    private String game;  // the title (low word) of the game the app runs: XX's 00197100, Generations' 00187000
    private String exported = "";  // (the last export's user/ folders, for the message)

    static File home(Context c) { return AppHome.home(c); }
    static File userDir(Context c) { return new File(home(c), "user"); }
    // (the save is where Settings -> Save folder says: the user folder's sdmc/, or the chosen folder's)
    static File saveDir(Context c, String title) { return SaveFolder.dataDir(SaveFolder.active(c), title); }
    static File extDir(Context c, String title) { return SaveFolder.extDir(SaveFolder.active(c), title); }
    private static File importDir(Context c) { return new File(home(c), "save_import"); }
    private static File recordFile(Context c) { return new File(home(c), "save_import.txt"); }

    /** A line of the last import's record (save_import.txt, for Share log) and of the system log. */
    static void record(Context c, boolean fresh, String line) {
        android.util.Log.i("MHXX", "save import: " + line);
        String stamp = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(new Date());
        try (FileOutputStream out = new FileOutputStream(recordFile(c), !fresh)) {
            out.write((stamp + " " + line + "\n").getBytes(StandardCharsets.UTF_8));
        } catch (IOException e) {
            android.util.Log.e("MHXX", "save import record: " + e);
        }
    }

    // ---- applying an import before the game starts (SaveFolderActivity.gate; GameActivity.onCreate for a test run)
    /**
     * The save staged in save_import/<title>/extdata (an extra data folder: user/system and the rest) takes the current
     * one's place, which is copied to save_backups first. Nothing is deleted before the new save is copied whole and
     * checked: the staged files are laid out as a save root of their own and SaveFolder.copySave moves them in by
     * renames. The save's files alone (no "whole" mark: a backup tool's, a folder's) keep the current extra data's other
     * files beside them, never its save files (an old system_backup beside a new system is no backup of it). If anything
     * fails the current save stays as it was. Tried once: the notice says what happened ({title, text}); null when
     * nothing was staged.
     */
    static String[] applyPending(Context c) {
        File staged = importDir(c), ready = new File(staged, "ready");
        if (!ready.exists()) return null;
        boolean es = Look.es();
        File root = SaveFolder.active(c), from = new File(staged, "root");
        String where = AppHome.read(new File(staged, "from.txt"));
        int hunters = 0;
        List<Game.Profile> games = new ArrayList<>();
        File backup = null;
        String error = null;
        try {
            SaveFolder.deleteTree(from);
            for (String t : SaveFolder.TITLES) {
                File src = new File(staged, t + "/extdata"), system = new File(src, "user/system");
                Game.Profile p = SaveFolder.profile(t);
                if (!system.isFile()) continue;
                if (system.length() != p.systemSize)
                    throw new IOException(es ? "su archivo system no está entero (" + system.length() + " bytes)"
                                             : "its system file isn't whole (" + system.length() + " bytes)");
                File ext = SaveFolder.extDir(from, t);
                SaveFolder.copyTree(src, ext);
                if (!new File(staged, t + "/whole").exists()) {
                    File[] mine = SaveFolder.dataDir(root, t).listFiles(File::isFile);
                    if (mine != null)
                        for (File k : mine) {
                            String n = k.getName();
                            if (Arrays.asList(SAVE_FILES).contains(n) || SaveFolder.base(n) != null || n.startsWith(".")
                                    || n.endsWith(".mh4u-copy") || new File(ext, "user/" + n).exists()) continue;
                            SaveFolder.copyChecked(k, new File(ext, "user/" + n));
                            record(c, false, "the current extra data's " + n + " stays with it");
                        }
                }
                hunters += Game.hunters(system);
                games.add(p);
            }
            if (games.isEmpty()) throw new IOException(es ? "no había nada preparado" : "nothing was staged");
            backup = SaveFolder.describe(root).valid ? SaveFolder.backup(c, root, "import") : null;
            SaveFolder.copySave(from, root);
            record(c, false, "applied in " + root + (backup != null ? ", the old save kept in " + backup : " (there was no save before)"));
        } catch (IOException e) {
            error = e.getMessage();
            record(c, false, "NOT applied, the save stays as it was: " + error);
        }
        SaveFolder.deleteTree(from);
        SaveFolder.deleteTree(staged);
        if (error != null)
            return new String[] {es ? "NO SE IMPORTÓ LA PARTIDA" : "THE SAVE WASN'T IMPORTED",
                    (es ? "No se pudo traer la partida: " : "The save couldn't be brought in: ") + error + ".\n\n"
                    + (es ? "Tu partida quedó como estaba. Puedes intentarlo otra vez en Ajustes, Sistema, Tu partida, Importar partida."
                          : "Your save is as it was. You can try again in Settings, System, Your game, Import save.")};
        // (the hunters as the system file counts them: left out when it says none or can't say)
        String who = hunters == 0 ? "" : es ? (hunters == 1 ? " (1 cazador)" : " (" + hunters + " cazadores)")
                                            : (hunters == 1 ? " (1 hunter)" : " (" + hunters + " hunters)");
        StringBuilder names = new StringBuilder();
        for (Game.Profile p : games) names.append(names.length() > 0 ? " + " : "").append(p.shortName);
        Game.Profile running = SaveFolder.profile(SaveFolder.gameTitle(c));
        String other = games.contains(running) ? "" : es
                ? " Es una partida de " + names + ": el juego la usa cuando la app corre ese juego (la de " + running.shortName + " no cambió)."
                : " It is a " + names + " save: the game uses it when the app runs that game (" + running.shortName + "'s didn't change).";
        String kept = backup == null ? "" : es ? "\n\nLa partida que tenías quedó guardada en save_backups/" + backup.getName() + "."
                                                : "\n\nThe save you had is kept in save_backups/" + backup.getName() + ".";
        return new String[] {es ? "PARTIDA IMPORTADA" : "SAVE IMPORTED",
                (es ? "Se trajo la partida de " + names + who : "The " + names + " save was brought in" + who)
                + (where.isEmpty() ? "" : (es ? " desde " : " from ") + where) + "." + other + " "
                + (es ? "Elige tu cazador en la selección de personaje del juego." : "Pick your hunter on the game's Character Select.") + kept};
    }

    // ---- the screen
    private int dp(int v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics());
    }
    private TextView text(String s, int size, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, size);
        t.setTextColor(color);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        return t;
    }
    private GradientDrawable plate(int fill, int r) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(fill);
        d.setStroke(dp(2), Look.EDGE);
        d.setCornerRadius(dp(r));
        return d;
    }
    private Button button(String s, boolean main) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextColor(main ? Look.GOLD : Look.TEXT);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        if (main) b.setTypeface(Typeface.DEFAULT_BOLD);
        Look.dress(b, 6);
        b.setPadding(dp(18), 0, dp(18), 0);
        return b;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        es = "es".equals(Locale.getDefault().getLanguage());
        export = getIntent().getBooleanExtra(EXTRA_EXPORT, false);
        game = SaveFolder.gameTitle(this);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setBackground(plate(Look.PANEL, 8));
        box.setPadding(dp(16), dp(12), dp(16), dp(12));
        TextView title = text(export ? (es ? "EXPORTAR PARTIDA" : "EXPORT SAVE") : (es ? "IMPORTAR PARTIDA" : "IMPORT SAVE"), 19, Look.GOLD, true);
        title.setGravity(Gravity.CENTER);
        box.addView(title);
        TextView intro = text(export
                ? (es ? "Elige una carpeta y ahí se crea otra, \"" + Game.SHORT + " save\" con la fecha, con la partida (los cazadores, las tarjetas de gremio y las misiones de evento van dentro) como la usan Azahar y Citra; su carpeta user es la copia de los datos extra que restauran Checkpoint y JKSM. Se copia lo último que guardaste en el juego."
                      : "Choose a folder and a new one is made there, \"" + Game.SHORT + " save\" with the date, with the save (the hunters, guild cards and event quests are inside it) as Azahar and Citra use it; its user folder is the extra data backup Checkpoint and JKSM restore. It copies what you last saved in the game.")
                : (es ? "Elige de dónde traer la partida. La actual queda guardada en save_backups antes de reemplazarla."
                      : "Choose where to bring the save from. The current one is kept in save_backups before it is replaced."),
                14, Look.TEXT, false);
        intro.setPadding(0, dp(6), 0, dp(8));
        box.addView(intro);
        list = new LinearLayout(this);
        list.setOrientation(LinearLayout.VERTICAL);
        box.addView(list);
        status = text("", 14, Look.GOLD, false);
        status.setPadding(0, dp(8), 0, dp(4));
        box.addView(status);
        Button back = button(es ? "Volver" : "Back", false);
        back.setOnClickListener(v -> finish());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, dp(44));
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        box.addView(back, lp);

        ScrollView scroll = new ScrollView(this);
        LinearLayout page = new LinearLayout(this);
        page.setGravity(Gravity.CENTER);
        page.setBackgroundColor(Look.PAGE);
        page.setPadding(dp(32), dp(16), dp(32), dp(16));
        int room = getResources().getDisplayMetrics().widthPixels - dp(64);
        page.addView(box, new LinearLayout.LayoutParams(Math.min(dp(620), room), LinearLayout.LayoutParams.WRAP_CONTENT));
        scroll.addView(page);
        scroll.setBackgroundColor(Look.PAGE);
        setContentView(scroll);

        if (export) {
            exportButton = button(es ? "Elegir carpeta" : "Choose a folder", true);
            exportButton.setOnClickListener(v -> {
                try {
                    startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK_FOLDER);
                } catch (android.content.ActivityNotFoundException e) {
                    say(es ? "Este teléfono no tiene selector de carpetas." : "This phone has no folder picker.", true);
                }
            });
            list.addView(exportButton, row());
            if (!hasSave()) {
                exportButton.setEnabled(false);
                say(es ? "Todavía no hay una partida para exportar." : "There is no save to export yet.", true);
            }
        } else {
            // (4u-native #16: a save the search doesn't reach, in any folder the player can point at)
            Button folder = button(es ? "Elegir carpeta" : "Choose a folder", true);
            folder.setOnClickListener(v -> browse());
            list.addView(folder, row());
            status.setText(es ? "Buscando partidas..." : "Looking for saves...");
            new Thread(this::findSources).start();
        }
    }

    // ---- choosing the folder the save is in (the game's folder browser, as MHGU's import has a picker)
    private void browse() {
        if (Build.VERSION.SDK_INT >= 30 ? !Environment.isExternalStorageManager()
                : checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) != android.content.pm.PackageManager.PERMISSION_GRANTED) {
            say(es ? "El juego no tiene permiso para leer tus carpetas: elige otra vez la carpeta del juego en Ajustes para darlo."
                   : "The game has no permission to read your folders: choose the game folder again in Settings to give it.", true);
            return;
        }
        FolderBrowser.open(this, null, es ? "ELIGE LA CARPETA DE TU PARTIDA" : "CHOOSE YOUR SAVE'S FOLDER",
                this::marks,
                (dir, holds) -> holds ? (es ? "✓ Aquí hay una partida." : "✓ There is a save here.")
                                      : (es ? "Entra a la carpeta de tu partida (la que tiene el archivo system) o a la de tu emulador (sdmc)."
                                            : "Go into your save's folder (the one with the system file) or your emulator's (sdmc)."),
                this::chosen, null, false);
    }

    /** The browser's ✓: a quick look (it runs for every folder listed), the places a save is usually kept below dir. */
    private boolean marks(File dir) {
        if (quick(dir) || quick(new File(dir, "user"))) return true;
        for (String t : SaveFolder.TITLES) {
            String id = SaveFolder.extId(t);
            for (String sub : new String[] {id + "/user", "00000000/" + id + "/user", "extdata/00000000/" + id + "/user"})
                if (quick(new File(dir, sub))) return true;
        }
        File n3ds = dir.getName().equals("Nintendo 3DS") ? dir : new File(dir, "Nintendo 3DS");
        if (!n3ds.isDirectory()) n3ds = new File(dir, "sdmc/Nintendo 3DS");
        if (n3ds.isDirectory() && !emulatorSaves(n3ds).isEmpty()) return true;
        File[] kids = dir.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));  // (an emulator's folder, a backup's dates)
        if (kids != null && kids.length <= 40)
            for (File k : kids)
                if (new File(k, "sdmc/Nintendo 3DS").isDirectory() || quick(k)) return true;
        // a backup tool's folder of games' extra data (3ds/Checkpoint/extdata, JKSM/ExtData): XX's or Generations' among them
        for (String sub : new String[] {"", "extdata", "ExtData", "Checkpoint/extdata", "3ds/Checkpoint/extdata", "JKSM/ExtData"}) {
            File games = sub.isEmpty() ? dir : new File(dir, sub);
            String n = games.getName().toLowerCase(Locale.ROOT), up = games.getParentFile() != null ? games.getParentFile().getName() : "";
            if (!n.equals("extdata") || !(up.equalsIgnoreCase("Checkpoint") || up.equalsIgnoreCase("JKSM"))) continue;
            File[] each = games.listFiles(File::isDirectory);
            if (each != null)
                for (File g : each)
                    if (Game.named(g.getName().toLowerCase(Locale.ROOT)) != null) return true;
        }
        return false;
    }

    /** A save's system file in dir, whole (a quick look: no listing). */
    private static boolean quick(File dir) {
        File system = new File(dir, "system");
        return system.isFile() && Game.bySystemSize(system.length()) != null;
    }

    /** "Use this folder": the saves in it or below it, looked for away from the screen; the best one is brought in. */
    private void chosen(File dir) {
        say(es ? "Buscando la partida en esa carpeta..." : "Looking for the save in that folder...", false);
        new Thread(() -> {
            List<Source> found = new ArrayList<>();
            int[] budget = {4000};
            collect(dir, 0, found, budget);
            Source best = best(found);
            String why = best != null ? null : nothingHere(dir);
            runOnUiThread(() -> {
                if (best == null) {
                    record(this, true, "chosen folder " + dir + ": " + why);
                    refuse(why);
                } else {
                    stage(best);
                }
            });
        }).start();
    }

    // ---- what a folder holds
    /**
     * A save found: the folder of its files (an extra data's user/, a backup tool's copy of it), the game its system
     * file is of (null: neither, by its size), the game its place names (null: it doesn't say), its whole extra data
     * folder in an emulator's tree (null: the files alone).
     */
    private static final class Source {
        File data, ext;
        Game.Profile game, named;
        String label, problem;  // problem: why it can't be brought in (null: it can)
        int hunters;
        long time;
    }

    /** The save's files in dir by name (system, system_backup, in any letter case). */
    private static Map<String, File> saveFiles(File dir) {
        Map<String, File> m = new LinkedHashMap<>();
        File[] files = dir.listFiles(File::isFile);
        if (files != null)
            for (File f : files) {
                String n = f.getName().toLowerCase(Locale.ROOT);
                if (Arrays.asList(SAVE_FILES).contains(n) && !m.containsKey(n)) m.put(n, f);
            }
        return m;
    }

    /** The game a save's place names: its extra data's id (Azahar, Citra), a backup tool's folder for it; null: none. */
    private static Game.Profile titleOf(File dir) {
        int up = 0;
        for (File d = dir; d != null && up < 8; d = d.getParentFile(), up++) {
            Game.Profile p = Game.named(d.getName().toLowerCase(Locale.ROOT));
            if (p != null) return p;
        }
        return null;
    }

    /** The whole extra data a save's user/ is in, in an emulator's tree (extdata/00000000/<its id>/user); else null. */
    private static File extFor(File data, Game.Profile game) {
        File ext = data.getParentFile(), all = ext != null ? ext.getParentFile() : null, top = all != null ? all.getParentFile() : null;
        if (game == null || top == null || !data.getName().equals("user") || !ext.getName().equalsIgnoreCase(game.extId)
                || !all.getName().equals("00000000") || !top.getName().equalsIgnoreCase("extdata")) return null;
        return ext;
    }

    /** The saves of an emulator's "Nintendo 3DS" folder: <id0>/<id1>/extdata/00000000/<id>/user, each game's. */
    private static List<File> emulatorSaves(File n3ds) {
        List<File> out = new ArrayList<>();
        File[] ids0 = n3ds.listFiles(File::isDirectory);
        if (ids0 != null)
            for (File id0 : ids0) {
                File[] ids1 = id0.listFiles(File::isDirectory);
                if (ids1 == null) continue;
                for (File id1 : ids1)
                    for (String t : SaveFolder.TITLES) {
                        File d = new File(id1, "extdata/00000000/" + SaveFolder.extId(t) + "/user");
                        if (new File(d, "system").isFile()) out.add(d);
                    }
            }
        return out;
    }

    /**
     * dir as a save (null: it holds no system file, or - strict, the storage's search - one that is neither game's whose
     * place doesn't name them either): where it comes from, and whether and why it can't be used.
     */
    private Source candidate(File dir, boolean strict) {
        if (!new File(dir, "system").isFile() && !new File(dir, "SYSTEM").isFile()) return null;
        Map<String, File> files = saveFiles(dir);
        File system = files.get("system");
        if (system == null) return null;
        Source s = new Source();
        s.data = dir;
        s.game = Game.bySystemSize(system.length());
        s.named = titleOf(dir);
        if (s.game == null && strict && s.named == null) return null;
        s.ext = extFor(dir, s.game);
        s.hunters = s.game != null ? Game.hunters(system) : 0;
        for (File f : files.values()) s.time = Math.max(s.time, f.lastModified());
        s.label = describe(s);
        s.problem = problem(s, system);
        return s;
    }

    /** Why a save can't be brought in, in the player's words; null: it can. */
    private String problem(Source s, File system) {
        if (inUse(s.data)) return es ? "Esa es la partida que el juego usa ahora." : "That is the save the game uses now.";
        String sizes = Game.XX.shortName + " " + Game.XX.systemSize + ", " + Game.GEN.shortName + " " + Game.GEN.systemSize;
        if (s.game == null && system.length() == GuSave.GU_SIZE)  // (the MHGU port's: GuSaveActivity converts it)
            return es ? "Esa es una partida del port de MHGU. Para traerla a XX usa Partida del port del GU (en Ajustes, Sistema, Tu partida). No se cambió nada."
                      : "That is a save of the MHGU port. To bring it to XX use Save from the GU port (in Settings, System, Your game). Nothing was changed.";
        if (s.game == null)
            return es ? "El archivo system de esa carpeta tiene " + system.length() + " bytes, y el de una partida tiene siempre lo "
                        + "mismo (" + sizes + "): no es una partida de estos juegos, o la copia está cortada o dañada. Cópiala otra vez, "
                        + "con el juego o el emulador cerrado. No se cambió nada."
                      : "The system file in that folder is " + system.length() + " bytes, and a save's is always the same ("
                        + sizes + "): it isn't a save of these games, or the copy is cut short or damaged. Copy it again, with "
                        + "the game or the emulator closed. Nothing was changed.";
        if (s.named != null && s.named != s.game)
            return es ? "El archivo system de esa carpeta es de una partida de " + s.game.name + " (por su tamaño), pero la carpeta "
                        + "dice " + s.named.name + ": revisa que sea la partida que quieres traer. No se cambió nada."
                      : "The system file in that folder is a " + s.game.name + " save (by its size), but the folder says "
                        + s.named.name + ": check that it is the save you want. Nothing was changed.";
        return null;
    }

    /** Every save in dir or below it (an emulator's tree, a backup tool's folders...): a walk of at most budget folders. */
    private void collect(File dir, int depth, List<Source> out, int[] budget) {
        if (depth > 9 || --budget[0] < 0 || out.size() > 40) return;
        if (dir.getName().equals("Nintendo 3DS")) {  // (an emulator's: straight to its games' extra data)
            for (File d : emulatorSaves(dir)) {
                Source s = candidate(d, false);
                if (s != null) out.add(s);
            }
            return;
        }
        Source s = candidate(dir, false);
        if (s != null) {
            out.add(s);
            return;
        }
        File[] kids = dir.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));
        if (kids == null) return;
        for (File k : kids) {
            if (k.getName().equals("content") || k.getName().equals("cache") || k.getName().equals("shaders")) continue;  // (an emulator's games and caches)
            collect(k, depth + 1, out, budget);
        }
    }

    /** The one to bring in: one that can be (the newest), else the first that can't (to say why). */
    private static Source best(List<Source> found) {
        Source best = null;
        for (Source s : found)
            if (s.problem == null && (best == null || s.time > best.time)) best = s;
        if (best == null && !found.isEmpty()) best = found.get(0);
        return best;
    }

    /** What a folder without a save holds, said (its extra data without the save, a raw save image, a .zip), or that it holds none. */
    private String nothingHere(File dir) {
        boolean ext = false, sav = false, zip = false;
        List<File> look = new ArrayList<>();
        look.add(dir);
        for (int i = 0; i < look.size() && i < 400; i++) {
            File d = look.get(i);
            String n = d.getName().toLowerCase(Locale.ROOT);
            for (Game.Profile p : Game.ALL) if (n.equals(p.extId.toLowerCase(Locale.ROOT)) || Game.backupFolder(p, n)) ext = true;
            File[] kids = d.listFiles();
            if (kids == null) continue;
            for (File k : kids) {
                String kn = k.getName().toLowerCase(Locale.ROOT);
                if (k.isDirectory()) { if (!kn.startsWith(".") && look.size() < 400) look.add(k); continue; }
                if (kn.endsWith(".sav")) sav = true;
                if (kn.endsWith(".zip") || kn.endsWith(".7z") || kn.endsWith(".rar")) zip = true;
            }
        }
        String both = Game.XX.shortName + (es ? " ni de " : " or ") + Game.GEN.shortName;
        if (ext)
            return es ? "Ahí están los datos extra del juego, pero sin su archivo system: no hay una partida guardada ahí. Si la "
                        + "copiaste, cópiala otra vez entera (la carpeta user, con system y system_backup)."
                      : "That holds the game's extra data, but without its system file: there is no save in it. If you copied it, "
                        + "copy it again whole (the user folder, with system and system_backup).";
        if (sav)
            return es ? "Ahí hay una imagen de partida (.sav): " + Game.XX.shortName + " y " + Game.GEN.shortName + " no guardan así, "
                        + "sino en los datos extra de la tarjeta SD. Respáldalos con Checkpoint o JKSM (extdata) en la consola e "
                        + "importa esa carpeta."
                      : "There's a raw save image there (.sav): " + Game.XX.shortName + " and " + Game.GEN.shortName + " don't save "
                        + "like that, but in the SD card's extra data. Back it up with Checkpoint or JKSM (extdata) on the console "
                        + "and import that folder.";
        String base = es ? "En esa carpeta no hay una partida de " + both + ". Elige la que tiene el archivo system (una copia de los datos extra de Checkpoint o JKSM), o la carpeta sdmc de tu emulador."
                         : "There is no " + both + " save in that folder. Choose the one with the system file (a Checkpoint or JKSM extra data backup), or your emulator's sdmc folder.";
        return zip ? base + (es ? " Si tu partida está en un .zip, descomprímelo primero." : " If your save is in a .zip, unzip it first.") : base;
    }

    private LinearLayout.LayoutParams row() {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(46));
        lp.setMargins(0, dp(3), 0, dp(3));
        return lp;
    }

    /** A found save's row: as tall as its label (a long one takes two lines). */
    private LinearLayout.LayoutParams rowWrap() {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.setMargins(0, dp(3), 0, dp(3));
        return lp;
    }

    // ---- the search of the storage
    private void findSources() {
        List<Source> found = new ArrayList<>();
        File root = Environment.getExternalStorageDirectory();
        List<File> starts = new ArrayList<>();
        starts.add(root);
        File[] mine = getExternalFilesDirs(null);
        if (mine != null)
            for (File f : mine) {
                if (f == null) continue;
                String p = f.getAbsolutePath();
                int cut = p.indexOf("/Android/data/");
                if (cut > 0 && !new File(p.substring(0, cut)).equals(root)) starts.add(new File(p.substring(0, cut)));
            }
        for (File s : starts) scan(s, 0, found);
        runOnUiThread(() -> show(found));
    }

    private void scan(File dir, int depth, List<Source> out) {
        if (depth > 6 || out.size() > 20) return;
        if (dir.getName().equals("Nintendo 3DS")) {  // (an emulator's: its saves are 6 levels further, past the search's depth)
            for (File d : emulatorSaves(dir)) {
                Source s = candidate(d, true);
                if (s != null && !inUse(s.data)) out.add(s);
            }
            return;
        }
        if (depth > 0) {
            Source s = candidate(dir, true);  // (a Checkpoint or JKSM backup, a save's own folder, the files copied by hand)
            if (s != null) {
                if (!inUse(s.data)) out.add(s);
                return;
            }
        }
        File[] kids = dir.listFiles(f -> f.isDirectory() && !f.getName().startsWith("."));
        if (kids == null) return;
        for (File k : kids) {
            if (depth == 0 && k.getName().equals("Android")) {
                File data = new File(k, "data");  // (other apps' folders: Android 11 and later keep them closed)
                File[] apps = data.listFiles(File::isDirectory);
                if (apps != null) for (File a : apps) if (!a.getName().equals(getPackageName())) scan(new File(a, "files"), 2, out);
                continue;
            }
            if (k.getName().equals("content")) continue;
            scan(k, depth + 1, out);
        }
    }

    /** A save the game itself uses (its own folder, or the save folder chosen): not something to import. */
    private boolean inUse(File dir) {
        String p = dir.getAbsolutePath();
        return p.startsWith(userDir(this).getAbsolutePath() + "/") || p.startsWith(SaveFolder.active(this).getAbsolutePath() + "/");
    }

    /** "Azahar · MHXX · 1 hunter · 2026-11-06 14:45": where it is, as the player would know it. */
    private String describe(Source s) {
        String p = s.data.getAbsolutePath(), low = p.toLowerCase(Locale.ROOT);
        String where = low.contains("citra") ? "Citra" : low.contains("azahar") ? "Azahar" : low.contains("lime3ds") ? "Lime3DS"
                     : low.contains("/checkpoint/") ? "Checkpoint" : low.contains("/jksm/") ? "JKSM" : null;
        if (where == null) {  // (the folder the player would know it by: the one that holds sdmc, else the save's own)
            String root = Environment.getExternalStorageDirectory().getAbsolutePath();
            int cut = p.indexOf("/sdmc/");
            String place = cut > 0 ? p.substring(0, cut) : p;
            where = place.startsWith(root + "/") ? place.substring(root.length() + 1) : new File(place).getName();
        }
        String which = s.game != null ? s.game.shortName : "?";
        String who = s.hunters == 0 ? "" : " · " + s.hunters + (es ? (s.hunters == 1 ? " cazador" : " cazadores") : (s.hunters == 1 ? " hunter" : " hunters"));
        String date = new SimpleDateFormat("yyyy-MM-dd HH:mm", Locale.ROOT).format(new Date(s.time));
        return where + " · " + which + who + " · " + date;
    }

    private void show(List<Source> found) {
        String both = Game.XX.shortName + (es ? " ni de " : " or ") + Game.GEN.shortName;
        status.setText(found.isEmpty()
                ? (es ? "La búsqueda no encontró ninguna partida de " + both + ". Usa Elegir carpeta y entra a la carpeta de tu partida (la que tiene el archivo system) o a la de tu emulador. Una partida dentro de Android/data de otra app hay que copiarla afuera primero."
                      : "The search found no " + both + " save. Use Choose a folder and go to your save's folder (the one with the system file) or your emulator's. A save inside another app's Android/data has to be copied out first.")
                : (es ? "Toca la partida que quieres traer, o elige su carpeta." : "Tap the save to bring in, or choose its folder."));
        for (Source s : found) {
            Button b = button("▸  " + s.label, s.problem == null);
            b.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            b.setMinHeight(dp(46));
            b.setPadding(dp(18), dp(6), dp(18), dp(6));
            b.setOnClickListener(v -> stage(s));
            list.addView(b, rowWrap());
        }
    }

    /**
     * The save into save_import/<its game's title>/extdata (checked first): an emulator's extra data whole (marked
     * "whole"), else the save's files into its user/ (a system_backup not whole is left out: the game makes it again).
     * Then the app starts again and the gate applies it.
     */
    private void stage(Source s) {
        record(this, true, "from " + s.data + " (" + s.label + "), the system file is "
                + (s.game == null ? "neither game's" : s.game.shortName + "'s") + ", the place says "
                + (s.named == null ? "nothing of the game" : s.named.shortName) + ", the app runs " + game
                + (s.ext != null ? ", whole extra data " + s.ext : ", the save's files alone"));
        if (s.problem != null) {
            record(this, false, "refused: " + s.problem);
            refuse(s.problem);
            return;
        }
        File staged = importDir(this);
        deleteTree(staged);
        File to = new File(staged, s.game.titleLow), ext = new File(to, "extdata");
        StringBuilder names = new StringBuilder();
        try {
            if (s.ext != null) {
                SaveFolder.copyTree(s.ext, ext);
                writeBytes(new File(to, "whole"), new byte[0]);
                names.append(" the whole extra data");
            } else {
                for (Map.Entry<String, File> f : saveFiles(s.data).entrySet()) {
                    if (f.getValue().length() != s.game.systemSize) {  // (system is whole: candidate said so)
                        record(this, false, f.getKey() + " left out: " + f.getValue().length() + " bytes");
                        continue;
                    }
                    SaveFolder.copyChecked(f.getValue(), new File(ext, "user/" + f.getKey()));
                    names.append(' ').append(f.getKey()).append('=').append(f.getValue().length());
                }
            }
            if (new File(ext, "user/system").length() != s.game.systemSize) throw new IOException("the system file didn't come whole");
        } catch (IOException e) {
            deleteTree(staged);
            record(this, false, "not copied: " + e.getMessage());
            say(es ? "No se pudo copiar esa partida. Cópiala a la memoria del teléfono y vuelve a intentarlo."
                   : "That save could not be copied. Copy it to the phone's storage and try again.", true);
            return;
        }
        String where = s.label.substring(0, s.label.indexOf(" · ") > 0 ? s.label.indexOf(" · ") : s.label.length());
        AppHome.writeText(new File(staged, "from.txt"), where);
        writeBytes(new File(staged, "ready"), new byte[0]);
        record(this, false, "staged for " + s.game.shortName + ":" + names);
        status.setTextColor(Look.GOLD);
        status.setText(es ? "Listo. El juego se reinicia y carga la partida." : "Done. The game restarts and loads the save.");
        list.removeAllViews();
        // the game may hold the old save in memory and write it at any moment: it is replaced before it starts again.
        // PhoenixActivity ends this process and opens the app at once, so the app's entry is what Android brings back (a
        // process that ended by itself first had the game's screen brought back without the entry, and a second restart)
        Intent intent = new Intent(this, PhoenixActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        intent.putExtra(PhoenixActivity.EXTRA_PID, Process.myPid());
        startActivity(intent);
    }

    /** Why a save can't come in: under the list and in a notice (a long list can hide the line under it). */
    private void refuse(String why) {
        say(why, true);
        if (!isFinishing())
            Look.notice(this, es ? "NO SE PUEDE IMPORTAR" : "IT CAN'T BE IMPORTED", why,
                    new Look.Choice(es ? "Entendido" : "OK", true, null));
    }

    private void say(String text, boolean bad) {
        status.setTextColor(bad ? Look.ALERT : Look.GOLD);
        status.setText(text);
    }

    private boolean hasSave() {
        for (String t : SaveFolder.TITLES)
            if (new File(saveDir(this, t), "system").exists()) return true;
        return false;
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != PICK_FOLDER || result != RESULT_OK || data == null || data.getData() == null) return;
        Uri tree = data.getData();
        exportButton.setEnabled(false);
        say(es ? "Copiando..." : "Copying...", false);
        new Thread(() -> {
            String folder = null, error = null;
            try {
                folder = doExport(tree);
            } catch (IOException | RuntimeException e) {
                android.util.Log.e("MHXX", "save export: " + e);
                error = e.getMessage();
            }
            final String done = folder, why = error;
            runOnUiThread(() -> {
                exportButton.setEnabled(true);
                if (done != null)
                    say(es ? "Listo: carpeta \"" + done + "\". Para Azahar o Citra, copia su carpeta sdmc sobre la del emulador. Para "
                             + "Checkpoint o JKSM, los archivos de su carpeta " + exported + " son la copia de los datos extra."
                           : "Done: folder \"" + done + "\". For Azahar or Citra, copy its sdmc folder over the emulator's. For "
                             + "Checkpoint or JKSM, the files in its " + exported + " folder are the extra data backup.", false);
                else
                    say((es ? "No se pudo copiar: " : "Could not copy it: ") + why, true);
            });
        }).start();
    }

    /**
     * A new folder in the one chosen, with each game's extra data whole in Azahar's layout (sdmc/.../extdata/00000000/
     * <id>/: user/ with the save, the format record, the icon, boss/); the files' sizes checked. Its name.
     */
    private String doExport(Uri tree) throws IOException {
        ContentResolver cr = getContentResolver();
        Uri parent = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
        String name = Game.SHORT + " save " + new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.ROOT).format(new Date());
        Uri out = null;
        StringBuilder users = new StringBuilder();
        for (String t : SaveFolder.TITLES) {
            File ext = extDir(this, t), system = new File(ext, "user/system");
            if (system.length() != SaveFolder.profile(t).systemSize) continue;  // (none, or not whole)
            if (out == null) out = DocumentsContract.createDocument(cr, parent, DocumentsContract.Document.MIME_TYPE_DIR, name);
            if (out == null) throw new IOException(es ? "esa carpeta no admite archivos nuevos" : "that folder takes no new files");
            copyOut(cr, ext, dirs(cr, out, "sdmc", "Nintendo 3DS", ZEROS, ZEROS, "extdata", "00000000"));
            users.append(users.length() > 0 ? (es ? " y " : " and ") : "").append("extdata/00000000/").append(SaveFolder.extId(t)).append("/user");
        }
        if (out == null) throw new IOException(es ? "todavía no hay una partida" : "there is no save yet");
        exported = users.toString();
        android.util.Log.i("MHXX", "save export: " + name + " (" + exported + ")");
        return name;
    }

    /** The folders `names` under `at`, made one inside the other (a folder already there is used). */
    private static Uri dirs(ContentResolver cr, Uri at, String... names) throws IOException {
        for (String n : names) at = child(cr, at, n, true);
        return at;
    }

    /** The child called `name` of the folder `dir`, made if it isn't there (a folder, or an empty file). */
    private static Uri child(ContentResolver cr, Uri dir, String name, boolean folder) throws IOException {
        Uri kids = DocumentsContract.buildChildDocumentsUriUsingTree(dir, DocumentsContract.getDocumentId(dir));
        try (android.database.Cursor c = cr.query(kids, new String[] {DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME}, null, null, null)) {
            while (c != null && c.moveToNext())
                if (name.equals(c.getString(1))) return DocumentsContract.buildDocumentUriUsingTree(dir, c.getString(0));
        }
        Uri made = DocumentsContract.createDocument(cr, dir, folder ? DocumentsContract.Document.MIME_TYPE_DIR : "application/octet-stream", name);
        if (made == null) throw new IOException(name);
        return made;
    }

    /** A file or a folder of the app's into the folder `to` (a document folder), under its own name. */
    private static void copyOut(ContentResolver cr, File from, Uri to) throws IOException {
        String own = from.getName();
        if (own.startsWith(".") || own.endsWith(".mh4u-copy") || own.endsWith(".tmp")) return;  // (the app's own, half-made copies)
        if (from.isDirectory()) {
            Uri dir = child(cr, to, from.getName(), true);
            File[] list = from.listFiles();
            if (list != null) for (File f : list) copyOut(cr, f, dir);
            return;
        }
        Uri file = child(cr, to, from.getName(), false);
        long copied = 0;
        try (FileInputStream in = new FileInputStream(from); OutputStream out = cr.openOutputStream(file, "wt")) {
            if (out == null) throw new IOException(from.getName());
            byte[] buf = new byte[1 << 16];
            for (int n; (n = in.read(buf)) > 0; copied += n) out.write(buf, 0, n);
        }
        if (copied != from.length()) throw new IOException(from.getName());
    }

    // ---- files
    static void copyTree(File from, File to) {
        if (!from.exists()) return;
        if (from.isDirectory()) {
            to.mkdirs();
            File[] list = from.listFiles();
            if (list != null) for (File f : list) copyTree(f, new File(to, f.getName()));
            return;
        }
        to.getParentFile().mkdirs();
        try (FileInputStream in = new FileInputStream(from); FileOutputStream out = new FileOutputStream(to)) {
            byte[] buf = new byte[1 << 16];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        } catch (IOException e) {
            android.util.Log.e("MHXX", "copy " + from + ": " + e);
        }
    }

    static void deleteTree(File f) {
        File[] list = f.listFiles();
        if (list != null) for (File k : list) deleteTree(k);
        f.delete();
    }

    static void writeBytes(File f, byte[] bytes) {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(bytes);
        } catch (IOException e) {
            android.util.Log.e("MHXX", "write " + f + ": " + e);
        }
    }
}
