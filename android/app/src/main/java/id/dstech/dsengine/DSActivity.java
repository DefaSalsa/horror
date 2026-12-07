package id.dstech.dsengine;

import org.libsdl.app.SDLActivity;

// Memuat SDL3 lalu library utama (libDSPlayer.so = game, atau libDSEngine.so = editor; dipilih di build.gradle lewat -PmainLib).
// Fungsi masuk SDL_main ada di src/player.cpp (DSPlayer) atau src/main.cpp (DSEngine).
public class DSActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", getString(R.string.ds_main_lib) }; // pustaka terakhir = library utama
    }
}
