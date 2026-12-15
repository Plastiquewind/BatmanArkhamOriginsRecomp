package com.arkhamoriginsrecomp.port;

/** Names this port shares between Java and native code: keep them equal to android/game/build.json ("library")
 *  and android/game/port_game.h (PORT_LOG_TAG, PORT_LOG_FILE). */
final class PortConfig {
    static final String LIBRARY = "arkhamorigins";          /* lib<library>.so */
    static final String LOG_TAG = "Origins";        /* PORT_LOG_TAG */
    static final String LOG_FILE = "arkhamorigins.log";   /* PORT_LOG_FILE, in userdata */
    private PortConfig() {}
}
