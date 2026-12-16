"""Batman: Arkham Origins' hooks of the shared APK build (ext/android-port-build/tools/build_apk.py).

resources(res): the app icon (the game's bat emblem) and the loading splash (its title), composed from the player's
installed game at build time, and the launcher's backdrop, drawn by tools/launcher_art.py; the repository holds none
of the game's art.
"""
import launcher_art


def resources(res):
    launcher_art.icon(res / "drawable-nodpi/ic_game.png")
    launcher_art.splash(res / "drawable-nodpi/game_splash.jpg")
    launcher_art.backdrop(res / "drawable-nodpi/launcher_backdrop.jpg")
