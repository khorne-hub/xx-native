package com.mh4u.port;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * A Monster Hunter XX save (this app's: extdata 00001971, user/system) to the MHGU port's (save_0/system) and back: the
 * same game's save on the two consoles. docs/xx-gu-saves.md says how the layout was found (both games' own readers run
 * over real saves); in short, the GU's file is a 0x24-byte head and then the XX's layout, with three differences:
 *
 *   - each of the 99 chat phrases of a hunter (sUI) is 104 bytes in the GU and 60 in XX (UTF-8 text, zeros after it);
 *   - the GU's common part has one more byte at its end (sGameControl +0xa5: 0 lets the game pick it at the next start);
 *   - the downloaded event quests' part (sFestaDownload) holds 140 quests in the GU and 100 in XX. It is not carried:
 *     the GU port reads its event quests from the game's files, XX from its own downloads.
 *
 * Everything else (the hunters, their items, equipment, Palicoes, guild cards, progress, the shared part) is the same
 * bytes at the same places of each hunter's part, so it is copied as it is. Only XX 1.4's and 1.0's layout (the same)
 * and the GU 1.4.0's are known; Generations' save is another (refused).
 */
final class GuSave {
    private GuSave() {}

    static final int XX_SIZE = 4726152, GU_SIZE = 5159100, GU_HEAD = 0x24;
    private static final int MARK = 0x36B2EE74, MARK_AT = 0x14;
    private static final int FORMAT = 0xC6;            // (the body's first word, the same in both)
    private static final int SLOT_HEAD = 0x278;        // a hunter's summary (Character Select), then its data
    private static final int CHAT_AT = 0x11D089;       // in a hunter's part: the chat phrases (the same place in both)
    private static final int CHATS = 72 + 27;
    private static final int COMMON = 0x1C, COMMON_SAME = 0xB280 - 0x1C;
    private static final int TAIL = 2;                 // (after the phrases: the last two bytes of sUI)

    /** One game's body (the file without the GU's head). */
    private static final class Layout {
        final int size, boxB, slot0, slot, msg, equipVtable;
        Layout(int size, int boxB, int slot0, int slot, int msg, int equipVtable) {
            this.size = size; this.boxB = boxB; this.slot0 = slot0; this.slot = slot; this.msg = msg; this.equipVtable = equipVtable;
        }
    }
    private static final Layout XX = new Layout(XX_SIZE, 0xB280, 0x126474, 0x11E7C0, 60, 0x00D18C28);
    private static final Layout GU = new Layout(GU_SIZE - GU_HEAD, 0xB281, 0x18CC78, 0x11F8C4, 104, 0x0193A514);

    /** What a conversion made and what it says: the new file, the hunters in it, what was left out (English, Spanish). */
    static final class Result {
        byte[] data;
        final String[] hunters = new String[3];    // (null: the slot is empty)
        final List<String> leftOut = new ArrayList<>(), leftOutEs = new ArrayList<>();
        String kept;                               // (what stays of the save it replaces, said to the player; or null)
        int hunterCount() {
            int n = 0;
            for (String h : hunters) if (h != null) n++;
            return n;
        }
    }

    /** Why a file can't be converted (the player's words, in both languages). */
    static final class Refused extends Exception {
        final String es;
        Refused(String en, String es) { super(en); this.es = es; }
    }

    static boolean isGuSave(byte[] f) {
        return f.length == GU_SIZE && u32(f, MARK_AT) == MARK;
    }

    static boolean isXxSave(byte[] f) {
        return f.length == XX_SIZE;
    }

    /** XX's system file to the GU's. */
    static Result xxToGu(byte[] xx) throws Refused {
        if (xx.length != XX_SIZE)
            throw new Refused("that isn't a Monster Hunter XX save (" + xx.length + " bytes, XX's are " + XX_SIZE + ")",
                    "eso no es una partida de Monster Hunter XX (" + xx.length + " bytes; las de XX tienen " + XX_SIZE + ")");
        check(xx, 0, XX, "XX");
        byte[] out = new byte[GU_SIZE];
        put32(out, 0x08, 4);
        put32(out, 0x10, 0x14);
        put32(out, MARK_AT, MARK);
        put32(out, 0x18, 0x0C);
        put32(out, 0x1C, GU.size);
        Result r = new Result();
        body(xx, 0, XX, out, GU_HEAD, GU, r);
        r.data = out;
        return r;
    }

    /** The GU's system file to XX's. */
    static Result guToXx(byte[] gu) throws Refused {
        if (gu.length != GU_SIZE || u32(gu, MARK_AT) != MARK)
            throw new Refused("that isn't a save of the MHGU port (" + gu.length + " bytes; its saves have " + GU_SIZE + " and a mark the game writes)",
                    "eso no es una partida del port de MHGU (" + gu.length + " bytes; las suyas tienen " + GU_SIZE + " y una marca que escribe el juego)");
        check(gu, GU_HEAD, GU, "GU");
        byte[] out = new byte[XX_SIZE];
        Result r = new Result();
        body(gu, GU_HEAD, GU, out, 0, XX, r);
        r.data = out;
        return r;
    }

    /**
     * GU -> XX over an XX save already here: that save's downloaded event quests (not a hunter's: the part all three share)
     * go into the new one, so bringing hunters from the GU doesn't lose them. True when there were some.
     */
    static boolean keepDownloads(byte[] xxNew, byte[] xxOld) {
        if (xxNew.length != XX_SIZE || xxOld == null || xxOld.length != XX_SIZE) return false;
        boolean any = false;
        for (int i = XX.boxB; i < XX.slot0 && !any; i++) any = xxOld[i] != 0;
        if (any) System.arraycopy(xxOld, XX.boxB, xxNew, XX.boxB, XX.slot0 - XX.boxB);
        return any;
    }

    /** The hunters' names in a save (either game's), for the messages; null for an empty slot. */
    static String[] hunters(byte[] f) {
        boolean gu = isGuSave(f);
        int at = gu ? GU_HEAD : 0;
        Layout l = gu ? GU : XX;
        String[] names = new String[3];
        for (int k = 0; k < 3; k++)
            if (f.length >= at + l.size && f[at + 4 + k] == 1) names[k] = name(f, at + l.slot0 + k * l.slot);
        return names;
    }

    // ---- the work
    private static void check(byte[] f, int at, Layout l, String game) throws Refused {
        boolean ok = u32(f, at) == FORMAT && u32(f, at + 8) == COMMON && u32(f, at + 0xC) == l.boxB;
        for (int k = 0; k < 3; k++) ok &= u32(f, at + 0x10 + 4 * k) == l.slot0 + k * l.slot;
        for (int k = 0; k < 3; k++) ok &= f[at + 4 + k] == 0 || f[at + 4 + k] == 1;
        if (!ok)
            throw new Refused("its " + game + " save has a layout this app doesn't know (it may be damaged): nothing was changed",
                    "su partida de " + game + " tiene una forma que la app no conoce (puede estar dañada): no se cambió nada");
    }

    private static void body(byte[] s, int sAt, Layout S, byte[] d, int dAt, Layout D, Result r) {
        boolean toGu = D == GU;
        // the head: the format word and the three slots' "in use" marks; then each part's place
        System.arraycopy(s, sAt, d, dAt, 8);
        put32(d, dAt + 0x08, COMMON);
        put32(d, dAt + 0x0C, D.boxB);
        for (int k = 0; k < 3; k++) put32(d, dAt + 0x10 + 4 * k, D.slot0 + k * D.slot);
        // the shared part (the guild cards received, the Palicoes for hire, the blacklist, the settings)
        System.arraycopy(s, sAt + COMMON, d, dAt + COMMON, COMMON_SAME);
        if (!toGu && s[sAt + 0xB280] != 0) {
            r.leftOut.add("a GU-only setting the GU sets again by itself");
            r.leftOutEs.add("un ajuste propio del GU, que el GU vuelve a poner solo");
        }
        // the downloaded event quests: not carried (left empty)
        for (int i = sAt + S.boxB; i < sAt + S.slot0; i++)
            if (s[i] != 0) {
                r.leftOut.add(toGu ? "the event quests XX downloaded (the GU port takes them from the game's files)"
                                   : "the GU's downloaded event quests (XX keeps its own downloads)");
                r.leftOutEs.add(toGu ? "las misiones de evento que bajó XX (el port del GU las toma de los archivos del juego)"
                                     : "las misiones de evento bajadas del GU (XX guarda las suyas)");
                break;
            }
        // the hunters
        int cut = 0;
        for (int k = 0; k < 3; k++) {
            int a = sAt + S.slot0 + k * S.slot, b = dAt + D.slot0 + k * D.slot;
            System.arraycopy(s, a, d, b, CHAT_AT);
            for (int i = 0; i < 7; i++) {  // (the summary's seven pieces of equipment: each game's own class mark)
                int o = 0x10C + 0x2C * i;
                if (u32(s, a + o) == S.equipVtable) put32(d, b + o, D.equipVtable);
            }
            for (int i = 0; i < CHATS; i++) {
                int from = a + CHAT_AT + i * S.msg, to = b + CHAT_AT + i * D.msg;
                int n = 0;
                while (n < S.msg && s[from + n] != 0) n++;
                if (n > D.msg - 1) {  // (only GU -> XX: a phrase longer than XX keeps, cut at a whole character)
                    n = D.msg - 1;
                    while (n > 0 && (s[from + n] & 0xC0) == 0x80) n--;
                    cut++;
                }
                System.arraycopy(s, from, d, to, n);
            }
            System.arraycopy(s, a + CHAT_AT + CHATS * S.msg, d, b + CHAT_AT + CHATS * D.msg, TAIL);
            if (d[dAt + 4 + k] == 1) r.hunters[k] = name(d, b);
        }
        if (cut > 0) {
            r.leftOut.add("the end of " + cut + (cut == 1 ? " chat phrase longer than XX keeps" : " chat phrases longer than XX keeps"));
            r.leftOutEs.add("el final de " + cut + (cut == 1 ? " frase del chat más larga de lo que guarda XX" : " frases del chat más largas de lo que guarda XX"));
        }
    }

    /** A hunter's name: the slot's first 32 bytes, UTF-8 up to the first zero. */
    private static String name(byte[] f, int at) {
        int n = 0;
        while (n < 32 && f[at + n] != 0) n++;
        String s = new String(f, at, n, StandardCharsets.UTF_8).trim();
        return s.isEmpty() ? "?" : s;
    }

    private static int u32(byte[] b, int o) {
        return (b[o] & 0xFF) | (b[o + 1] & 0xFF) << 8 | (b[o + 2] & 0xFF) << 16 | (b[o + 3] & 0xFF) << 24;
    }

    private static void put32(byte[] b, int o, int v) {
        b[o] = (byte) v; b[o + 1] = (byte) (v >> 8); b[o + 2] = (byte) (v >> 16); b[o + 3] = (byte) (v >> 24);
    }
}
