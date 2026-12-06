package com.mh4u.port;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Process;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.List;
import java.util.Locale;

/**
 * Settings -> Your game -> Save from the GU port / Save for the GU port: a Monster Hunter XX save to the MHGU port's and
 * back (GuSave converts; docs/xx-gu-saves.md says what moves and what doesn't).
 *
 * From the GU: the player picks the GU's file system (the folder "MHGU_save_<date>" that the GU app's Export save makes,
 * or save/save_0 of its PC version). It is checked and converted here, the hunters and what is left out are shown, and
 * only then is it staged as Import save stages a save (save_import/, the start gate applies it before the game runs: the
 * current XX save goes to save_backups first, the new one comes in whole or not at all) and the app starts again.
 * For the GU: XX's save (in the save folder, when one is chosen) is converted into a new folder "MHGU_save_<date>" in
 * a folder the player picks: the GU app's Import save takes its file system, as it takes its own exports.
 */
public class GuSaveActivity extends Activity {
    static final String EXTRA_EXPORT = "export";
    private static final int PICK_FILE = 1, PICK_FOLDER = 2;

    private boolean es, export;
    private TextView status;
    private Button main;
    private GuSave.Result ready;     // (export: converted, waiting for the folder)

    private int dp(int v) { return Look.dp(this, v); }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        es = Look.es();
        export = getIntent().getBooleanExtra(EXTRA_EXPORT, false);

        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setBackground(Look.plate(this, Look.PANEL, 8));
        box.setPadding(dp(18), dp(12), dp(18), dp(14));
        TextView title = Look.text(this, export ? (es ? "PARTIDA PARA EL PORT DEL GU" : "SAVE FOR THE GU PORT")
                                                : (es ? "PARTIDA DEL PORT DEL GU" : "SAVE FROM THE GU PORT"), 19, Look.GOLD, true);
        title.setGravity(Gravity.CENTER);
        box.addView(title);
        View rule = new View(this);
        rule.setBackgroundColor(Look.EDGE);
        LinearLayout.LayoutParams ruleSize = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(1));
        ruleSize.setMargins(dp(40), dp(8), dp(40), dp(6));
        box.addView(rule, ruleSize);
        TextView intro = Look.text(this, export ? exportIntro() : importIntro(), 14, Look.TEXT, false);
        intro.setLineSpacing(dp(2), 1);
        intro.setPadding(0, dp(4), 0, dp(6));
        box.addView(intro);
        TextView warn = Look.text(this, leftOutNote(), 13, Look.ALERT, false);
        warn.setLineSpacing(dp(2), 1);
        warn.setPadding(dp(10), dp(8), dp(10), dp(8));
        warn.setBackground(Look.plate(this, Look.PAGE, 6, Look.ALERT, 1));
        box.addView(warn);
        status = Look.text(this, "", 14, Look.GOLD, true);
        status.setGravity(Gravity.CENTER);
        status.setPadding(0, dp(8), 0, dp(2));
        box.addView(status);

        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        row.setPadding(0, dp(8), 0, 0);
        main = Look.button(this, export ? (es ? "Elegir carpeta" : "Choose a folder") : (es ? "Elegir archivo" : "Choose the file"), true);
        main.setOnClickListener(v -> pick());
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(0, dp(46), 1);
        size.setMargins(dp(6), 0, dp(6), 0);
        row.addView(main, size);
        Button close = Look.button(this, es ? "Volver" : "Back", false);
        close.setOnClickListener(v -> finish());
        row.addView(close, new LinearLayout.LayoutParams(size));
        box.addView(row);

        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(Look.PAGE);
        scroll.setFillViewport(true);
        LinearLayout page = new LinearLayout(this);
        page.setGravity(Gravity.CENTER);
        page.setPadding(dp(28), dp(12), dp(28), dp(12));
        int room = getResources().getDisplayMetrics().widthPixels - dp(56);
        page.addView(box, new LinearLayout.LayoutParams(Math.min(dp(640), room), LinearLayout.LayoutParams.WRAP_CONTENT));
        scroll.addView(page);
        setContentView(scroll);

        if (export && xxSave() == null) {
            main.setEnabled(false);
            say(es ? "Todavía no hay una partida de Monster Hunter XX para exportar." : "There is no Monster Hunter XX save to export yet.", true);
        }
    }

    // ---- the texts
    private String importIntro() {
        return es
                ? "Trae a los cazadores de tu partida del port de Monster Hunter Generations Ultimate (el GU) a Monster Hunter XX: "
                  + "son el mismo juego, así que vienen con su equipo, objetos, Felynes, progreso y tarjetas de gremio.\n\n"
                  + "En el GU para teléfonos usa Ajustes, Exportar partida, y elige aquí el archivo system de la carpeta MHGU_save "
                  + "que hizo. En su versión de PC, el archivo system de su carpeta save/save_0.\n\n"
                  + "Los tres cazadores de XX que tengas ahora se reemplazan por los del GU. Antes, tu partida actual se guarda "
                  + "entera en save_backups, y puedes volver a ella con Importar partida."
                : "Brings the hunters of your Monster Hunter Generations Ultimate port save (the GU) to Monster Hunter XX: it is "
                  + "the same game, so they come with their equipment, items, Palicoes, progress and guild cards.\n\n"
                  + "In the GU for phones use Settings, Export save, and choose here the system file of the MHGU_save folder it "
                  + "made. In its PC version, the system file of its save/save_0 folder.\n\n"
                  + "The three XX hunters you have now are replaced by the GU's. Your current save is kept whole in save_backups "
                  + "first, and Import save brings it back.";
    }

    private String exportIntro() {
        return es
                ? "Pasa tu partida de Monster Hunter XX al port de Monster Hunter Generations Ultimate (el GU), con los tres "
                  + "cazadores, su equipo, objetos, Felynes y progreso. Tu partida de XX no cambia.\n\n"
                  + "Elige una carpeta y ahí se crea otra, MHGU_save con la fecha, con los archivos system y system_backup del GU. "
                  + "En el GU usa Ajustes, Importar partida, y elige ese archivo system: el GU guarda una copia de su partida "
                  + "antes de reemplazarla."
                : "Takes your Monster Hunter XX save to the Monster Hunter Generations Ultimate port (the GU), with the three "
                  + "hunters, their equipment, items, Palicoes and progress. Your XX save doesn't change.\n\n"
                  + "Choose a folder and a new one is made there, MHGU_save with the date, with the GU's files system and "
                  + "system_backup. In the GU use Settings, Import save, and choose that system file: the GU keeps a copy of "
                  + "its save before replacing it.";
    }

    private String leftOutNote() {
        return es
                ? "Qué no pasa: las misiones de evento descargadas (cada juego tiene las suyas) y un ajuste del GU que el GU "
                  + "vuelve a poner solo. Las frases del chat de más de 59 letras se cortan al llegar a XX.\n"
                  + "El equipo de un DLC que solo salió en una región puede no verse o no andar en el otro juego: quítatelo "
                  + "antes de pasar la partida."
                : "What doesn't come along: downloaded event quests (each game has its own) and a GU setting the GU sets "
                  + "again by itself. Chat phrases longer than 59 letters are cut when they reach XX.\n"
                  + "Equipment from DLC that came out in only one region may not show or work in the other game: take it off "
                  + "before moving the save.";
    }

    private void say(String text, boolean bad) {
        status.setTextColor(bad ? Look.ALERT : Look.GOLD);
        status.setText(text);
    }

    // ---- choosing
    private void pick() {
        try {
            if (export) {
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), PICK_FOLDER);
            } else {
                Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                startActivityForResult(i, PICK_FILE);
            }
        } catch (android.content.ActivityNotFoundException e) {
            say(es ? "Este teléfono no tiene selector de archivos." : "This phone has no file picker.", true);
        }
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        main.setEnabled(false);
        say(es ? "Leyendo la partida..." : "Reading the save...", false);
        if (request == PICK_FILE) new Thread(() -> readGu(uri)).start();
        else if (request == PICK_FOLDER) new Thread(() -> convertXx(uri)).start();
    }

    // ---- from the GU
    private void readGu(Uri uri) {
        String why = null;
        GuSave.Result r = null;
        String from = uri.getLastPathSegment();
        try {
            long size = sizeOf(uri);
            if (size >= 0 && size != GuSave.GU_SIZE) throw new GuSave.Refused(notGu(size, false), notGu(size, true));
            byte[] f = readAll(uri, GuSave.GU_SIZE + 1);
            if (f.length != GuSave.GU_SIZE || !GuSave.isGuSave(f)) throw new GuSave.Refused(notGu(f.length, false), notGu(f.length, true));
            r = GuSave.guToXx(f);
            File mine = xxSave();  // (XX's downloaded event quests, the part all hunters share: they stay)
            if (mine != null && GuSave.keepDownloads(r.data, readFile(mine))) {
                r.kept = es ? "Las misiones de evento que bajaste en XX se quedan." : "The event quests you downloaded in XX stay.";
            }
        } catch (GuSave.Refused e) {
            why = es ? e.es : e.getMessage();
        } catch (IOException | RuntimeException e) {
            why = (es ? "no se pudo leer ese archivo: " : "that file couldn't be read: ") + e.getMessage();
        }
        final GuSave.Result done = r;
        final String error = why;
        SaveActivity.record(this, true, "from the GU port: " + from + (error != null ? " refused: " + error : ", converted, hunters " + names(done)));
        runOnUiThread(() -> {
            main.setEnabled(true);
            if (done == null) { refuse(error); return; }
            say("", false);
            confirmImport(done);
        });
    }

    private String notGu(long size, boolean es) {
        return es ? "ese archivo no es una partida del port del GU (tiene " + size + " bytes; la del GU tiene " + GuSave.GU_SIZE
                    + "). Elige el archivo llamado system de la carpeta que hizo Exportar partida en el GU"
                  : "that file isn't a save of the GU port (it has " + size + " bytes; the GU's has " + GuSave.GU_SIZE
                    + "). Choose the file named system in the folder the GU's Export save made";
    }

    private void confirmImport(GuSave.Result r) {
        SaveFolder.Info now = SaveFolder.describe(SaveFolder.active(this));
        String keep = now.valid
                ? (es ? "Tu partida de ahora (" + SaveFolder.line(now, true) + ") se guarda antes en save_backups."
                      : "Your save now (" + SaveFolder.line(now, false) + ") is kept in save_backups first.")
                : (es ? "Todavía no tenías una partida." : "You had no save yet.");
        String body = (es ? "Cazadores que llegan: " : "Hunters coming in: ") + names(r) + "\n\n" + keep + "\n\n"
                + leftOutLine(r) + (r.kept != null ? " " + r.kept : "")
                + (es ? "\n\nEl juego se reinicia y carga la partida." : "\n\nThe game starts again and loads the save.");
        Look.notice(this, es ? "¿TRAER ESTA PARTIDA?" : "BRING THIS SAVE IN?", body,
                new Look.Choice(es ? "Traerla" : "Bring it in", true, () -> stage(r)),
                new Look.Choice(es ? "Cancelar" : "Cancel", false, () -> say(es ? "No se cambió nada." : "Nothing was changed.", false)));
    }

    /** Into save_import/ as Import save stages a save; then the app starts again and the start gate applies it. */
    private void stage(GuSave.Result r) {
        File staged = new File(AppHome.home(this), "save_import");
        SaveActivity.deleteTree(staged);
        File user = new File(staged, Game.XX.titleLow + "/extdata/user");
        try {
            for (String name : Game.SAVE_FILES) writeChecked(new File(user, name), r.data);
        } catch (IOException e) {
            SaveActivity.deleteTree(staged);
            SaveActivity.record(this, false, "not staged: " + e.getMessage());
            refuse(es ? "No se pudo preparar la partida (" + e.getMessage() + "). No se cambió nada."
                      : "The save couldn't be made ready (" + e.getMessage() + "). Nothing was changed.");
            return;
        }
        AppHome.writeText(new File(staged, "from.txt"), es ? "el port del GU" : "the GU port");
        SaveActivity.writeBytes(new File(staged, "ready"), new byte[0]);
        SaveActivity.record(this, false, "staged for MHXX from the GU port, left out: " + r.leftOut);
        say(es ? "Listo. El juego se reinicia y carga la partida." : "Done. The game starts again and loads the save.", false);
        main.setEnabled(false);
        Intent intent = new Intent(this, PhoenixActivity.class);
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        intent.putExtra(PhoenixActivity.EXTRA_PID, Process.myPid());
        startActivity(intent);
    }

    // ---- for the GU
    /** XX's save file in the save folder (the one the game uses), or null when there is none, whole. */
    private File xxSave() {
        File f = new File(SaveFolder.dataDir(SaveFolder.active(this), Game.XX.titleLow), "system");
        return f.length() == GuSave.XX_SIZE ? f : null;
    }

    private void convertXx(Uri tree) {
        String why = null;
        GuSave.Result r = null;
        try {
            File f = xxSave();
            if (f == null) throw new IOException(es ? "todavía no hay una partida de XX" : "there is no XX save yet");
            r = GuSave.xxToGu(readFile(f));
        } catch (GuSave.Refused e) {
            why = es ? e.es : e.getMessage();
        } catch (IOException | RuntimeException e) {
            why = e.getMessage();
        }
        final GuSave.Result done = r;
        final String error = why;
        runOnUiThread(() -> {
            main.setEnabled(true);
            if (done == null) { refuse((es ? "No se pudo convertir: " : "It couldn't be converted: ") + error + "."); return; }
            say("", false);
            String body = (es ? "Cazadores que pasan: " : "Hunters going: ") + names(done) + "\n\n" + leftOutLine(done)
                    + (es ? "\n\nTu partida de XX no cambia." : "\n\nYour XX save doesn't change.");
            Look.notice(this, es ? "¿CREAR LA PARTIDA PARA EL GU?" : "MAKE THE SAVE FOR THE GU?", body,
                    new Look.Choice(es ? "Crearla" : "Make it", true, () -> {
                        main.setEnabled(false);
                        say(es ? "Copiando..." : "Copying...", false);
                        new Thread(() -> writeExport(tree, done)).start();
                    }),
                    new Look.Choice(es ? "Cancelar" : "Cancel", false, () -> say(es ? "No se creó nada." : "Nothing was made.", false)));
        });
    }

    private void writeExport(Uri tree, GuSave.Result r) {
        String folder = null, why = null;
        try {
            ContentResolver cr = getContentResolver();
            Uri parent = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
            folder = "MHGU_save_" + new SimpleDateFormat("yyyy-MM-dd_HH-mm-ss", Locale.US).format(new Date());
            Uri dir = DocumentsContract.createDocument(cr, parent, DocumentsContract.Document.MIME_TYPE_DIR, folder);
            if (dir == null) throw new IOException(es ? "esa carpeta no admite archivos nuevos" : "that folder takes no new files");
            for (String name : Game.SAVE_FILES) {
                Uri to = DocumentsContract.createDocument(cr, dir, "application/octet-stream", name);
                if (to == null) throw new IOException(name);
                try (OutputStream out = cr.openOutputStream(to, "wt")) {
                    if (out == null) throw new IOException(name);
                    out.write(r.data);
                }
                if (sizeOf(to) >= 0 && sizeOf(to) != r.data.length) throw new IOException(name + (es ? " no quedó entero" : " wasn't written whole"));
            }
            android.util.Log.i("MH3U", "save for the GU port: " + folder + ", hunters " + names(r));
        } catch (IOException | RuntimeException e) {
            why = e.getMessage();
        }
        final String done = why == null ? folder : null, error = why;
        runOnUiThread(() -> {
            main.setEnabled(true);
            if (done != null)
                say(es ? "Listo: carpeta " + done + ". En el GU: Ajustes, Importar partida, y elige su archivo system."
                       : "Done: folder " + done + ". In the GU: Settings, Import save, and choose its system file.", false);
            else
                refuse((es ? "No se pudo crear: " : "It couldn't be made: ") + error + ".");
        });
    }

    // ---- small things
    private String names(GuSave.Result r) {
        StringBuilder s = new StringBuilder();
        if (r != null)
            for (String h : r.hunters) if (h != null) s.append(s.length() > 0 ? ", " : "").append(h);
        return s.length() > 0 ? s.toString() : (es ? "ninguno (la partida no tiene cazadores)" : "none (the save has no hunters)");
    }

    private String leftOutLine(GuSave.Result r) {
        List<String> l = es ? r.leftOutEs : r.leftOut;
        if (l.isEmpty()) return es ? "No queda nada afuera de esta partida." : "Nothing of this save is left out.";
        StringBuilder s = new StringBuilder(es ? "Queda afuera: " : "Left out: ");
        for (int i = 0; i < l.size(); i++) s.append(i > 0 ? "; " : "").append(l.get(i));
        return s.append('.').toString();
    }

    private void refuse(String why) {
        say(why, true);
        if (!isFinishing())
            Look.notice(this, es ? "NO SE PUDO" : "IT COULDN'T BE DONE", why, new Look.Choice(es ? "Entendido" : "OK", true, null));
    }

    private long sizeOf(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[] {OpenableColumns.SIZE}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) return c.getLong(0);
        } catch (RuntimeException ignored) {
        }
        return -1;
    }

    /** A picked file's bytes, at most max (one more than a save, to see a bigger file is bigger). */
    private byte[] readAll(Uri uri, int max) throws IOException {
        try (InputStream in = getContentResolver().openInputStream(uri)) {
            if (in == null) throw new IOException(es ? "no se pudo abrir" : "it couldn't be opened");
            byte[] b = new byte[max];
            int n = 0;
            for (int k; n < max && (k = in.read(b, n, max - n)) > 0; ) n += k;
            return n == max ? b : java.util.Arrays.copyOf(b, n);
        }
    }

    /** A save file of the app's, whole. */
    private byte[] readFile(File f) throws IOException {
        byte[] b = new byte[(int) f.length()];
        try (FileInputStream in = new FileInputStream(f)) {
            int n = 0;
            for (int k; n < b.length && (k = in.read(b, n, b.length - n)) > 0; ) n += k;
            if (n != b.length) throw new IOException(es ? "la partida no se leyó entera" : "the save wasn't read whole");
        }
        return b;
    }

    /** A file written beside its place, its size checked, then renamed into it. */
    private static void writeChecked(File f, byte[] data) throws IOException {
        File dir = f.getParentFile();
        if (dir != null && !dir.isDirectory() && !dir.mkdirs()) throw new IOException("couldn't make " + dir);
        File tmp = new File(dir, f.getName() + ".tmp");
        try (java.io.FileOutputStream out = new java.io.FileOutputStream(tmp)) {
            out.write(data);
            out.getFD().sync();
        }
        if (tmp.length() != data.length || !tmp.renameTo(f)) {
            tmp.delete();
            throw new IOException("couldn't write " + f.getName());
        }
    }
}
