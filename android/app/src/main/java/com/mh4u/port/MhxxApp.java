package com.mh4u.port;

import android.app.Application;

/** Picks the current game (Game.select) before any screen reads Game's values. */
public final class MhxxApp extends Application {
    @Override
    public void onCreate() {
        super.onCreate();
        Game.select(this);
    }
}
