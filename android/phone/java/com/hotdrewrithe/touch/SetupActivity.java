package com.hotdrewrithe.touch;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * First start: the player's own game files, picked with Android's file picker, copied into the app's folder
 * (files/hotd.zip and files/pc/). With both there, the game starts at once.
 */
public class SetupActivity extends Activity {
    private static final int PICK_ARCADE = 1, PICK_PC = 2;

    private TextView status;
    private Button arcadeButton, pcButton;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (base() != null && hasArcade() && hasPc()) {
            play();
            return;
        }
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER_HORIZONTAL);
        page.setPadding(48, 32, 48, 32);
        status = new TextView(this);
        status.setTextSize(16);
        page.addView(status);
        arcadeButton = button(page, "1. Escolher o ROM do arcade (hotd.zip)", PICK_ARCADE);
        pcButton = button(page, "2. Escolher o jogo de 1998 (.zip: pasta instalada ou CD .bin/.cue)", PICK_PC);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(page);
        setContentView(scroll);
        FullScreen.apply(getWindow());
        refresh("");
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) FullScreen.apply(getWindow());
    }

    private Button button(LinearLayout page, String text, final int request) {
        Button b = new Button(this);
        b.setText(text);
        b.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                startActivityForResult(i, request);
            }
        });
        page.addView(b);
        return b;
    }

    private File base() {
        return getExternalFilesDir(null);
    }

    private boolean hasArcade() {
        return new File(base(), "hotd.zip").isFile();
    }

    private boolean hasPc() {
        return findExe(new File(base(), "pc")) != null;
    }

    private static File findExe(File dir) {
        File[] list = dir.listFiles();
        if (list == null) return null;
        for (File f : list)
            if (f.isFile() && f.getName().equalsIgnoreCase("THOTD.EXE")) return f;
        return null;
    }

    private void refresh(String message) {
        status.setText("O jogo precisa dos SEUS arquivos originais (nada vem no APK).\n\n"
            + "ROM do arcade (MAME \"hotd\", Revision A): " + (hasArcade() ? "OK" : "falta") + "\n"
            + "Jogo de 1998 (.zip da pasta instalada ou do CD .bin/.cue): " + (hasPc() ? "OK" : "falta")
            + (message.isEmpty() ? "" : "\n\n" + message));
    }

    private void play() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    @Override
    protected void onActivityResult(final int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        final Uri uri = data.getData();
        arcadeButton.setEnabled(false);
        pcButton.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        refresh("Importando, aguarde. Uma imagem de CD pode levar alguns minutos. Não feche o app.");
        new Thread(new Runnable() {
            @Override
            public void run() {
                String error = "";
                try {
                    if (request == PICK_ARCADE) importArcade(uri);
                    else importPc(uri);
                } catch (Exception | UnsatisfiedLinkError e) {
                    error = "Erro: " + e.getMessage();
                }
                final String message = error;
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                        arcadeButton.setEnabled(true);
                        pcButton.setEnabled(true);
                        if (message.isEmpty() && hasArcade() && hasPc()) play();
                        else refresh(message);
                    }
                });
            }
        }).start();
    }

    private InputStream open(Uri uri) throws IOException {
        InputStream in = getContentResolver().openInputStream(uri);
        if (in == null) throw new IOException("não foi possível abrir o arquivo");
        return in;
    }

    private static void copy(InputStream in, File to) throws IOException {
        File parent = to.getParentFile();
        if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("não foi possível criar a pasta");
        try (OutputStream out = new FileOutputStream(to)) {
            byte[] buffer = new byte[1 << 16];
            for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
        }
    }

    private void importArcade(Uri uri) throws IOException {
        File part = new File(base(), "hotd.part");
        try (InputStream in = open(uri)) {
            copy(in, part);
        }
        // (the ROM set's contents are checked by the game itself)
        File to = new File(base(), "hotd.zip");
        to.delete();
        if (!part.renameTo(to)) throw new IOException("não foi possível salvar hotd.zip");
    }

    /**
     * The zip unpacked. An installed game (THOTD.EXE at any depth): its folder becomes files/pc. A CD image (.cue and
     * .bin, or .iso): the disc's files are copied out first.
     */
    private void importPc(Uri uri) throws IOException {
        File temp = new File(base(), "pc_import");
        File disc = new File(base(), "pc_disc");
        delete(temp);
        delete(disc);
        String root = temp.getCanonicalPath() + File.separator;
        try (ZipInputStream zip = new ZipInputStream(open(uri))) {
            for (ZipEntry entry; (entry = zip.getNextEntry()) != null; ) {
                if (entry.isDirectory()) continue;
                File to = new File(temp, entry.getName().replace('\\', '/'));
                if (!to.getCanonicalPath().startsWith(root)) throw new IOException("zip com caminho inválido");
                copy(zip, to);
            }
            File game = findGameDir(temp);
            if (game == null) {
                File image = findImage(temp);
                if (image == null)
                    throw new IOException("o .zip não tem THOTD.EXE nem imagem de CD (.cue/.bin ou .iso)");
                String error = DiscImport.run(image.getAbsolutePath(), disc.getAbsolutePath());
                if (!error.isEmpty()) throw new IOException(error);
                game = findGameDir(disc);
                if (game == null) throw new IOException("THOTD.EXE não encontrado dentro da imagem de CD");
                File music = new File(disc, "Music");
                if (!game.equals(disc) && music.isDirectory() && !music.renameTo(new File(game, "Music")))
                    throw new IOException("não foi possível salvar a música do CD");
            }
            File pc = new File(base(), "pc");
            delete(pc);
            if (!game.renameTo(pc)) throw new IOException("não foi possível salvar os arquivos do PC");
        } finally {
            delete(temp);
            delete(disc);   // (gone already when it became files/pc)
        }
    }

    /** The .cue if there is one, else the largest .iso / .img / .bin; null: no CD image. */
    private static File findImage(File dir) {
        File best = null;
        File[] list = dir.listFiles();
        if (list == null) return null;
        for (File f : list) {
            File found = f;
            if (f.isDirectory()) {
                found = findImage(f);
                if (found == null) continue;
            } else if (!isCue(f)) {
                String n = f.getName().toLowerCase(Locale.ROOT);
                if (!n.endsWith(".bin") && !n.endsWith(".iso") && !n.endsWith(".img")) continue;
            }
            if (best == null || (isCue(found) && !isCue(best))
                    || (isCue(found) == isCue(best) && found.length() > best.length()))
                best = found;
        }
        return best;
    }

    private static boolean isCue(File f) {
        return f.getName().toLowerCase(Locale.ROOT).endsWith(".cue");
    }

    private static File findGameDir(File dir) {
        if (findExe(dir) != null) return dir;
        File[] list = dir.listFiles();
        if (list == null) return null;
        for (File f : list) {
            if (!f.isDirectory()) continue;
            File found = findGameDir(f);
            if (found != null) return found;
        }
        return null;
    }

    private static void delete(File f) {
        File[] list = f.listFiles();
        if (list != null)
            for (File child : list) delete(child);
        f.delete();
    }
}
