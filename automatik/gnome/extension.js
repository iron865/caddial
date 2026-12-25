// Unter Wayland darf nur GNOME selbst wissen, welches Fenster vorne ist.
// Diese Erweiterung schreibt Programm und Titel in eine Datei, die nur der
// angemeldete Benutzer lesen kann und die beim Abmelden verschwindet.
import GLib from 'gi://GLib';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';

const DATEI = GLib.build_filenamev([GLib.get_user_runtime_dir(), 'caddial-fenster']);

export default class CadDial extends Extension {
    enable() {
        this._alt = null;
        this._fokus = global.display.connect('notify::focus-window', () => this._wechsel());
        this._wechsel();
    }

    disable() {
        global.display.disconnect(this._fokus);
        this._loesen();
        GLib.unlink(DATEI);
    }

    _loesen() {
        for (const id of this._ids ?? [])
            this._fenster.disconnect(id);
        this._ids = [];
        this._fenster = null;
    }

    _wechsel() {
        this._loesen();
        this._fenster = global.display.focus_window;
        if (this._fenster) {
            this._ids = ['notify::title', 'notify::wm-class', 'notify::gtk-application-id']
                .map(s => this._fenster.connect(s, () => this._schreiben()));
        }
        this._schreiben();
    }

    _schreiben() {
        const f = this._fenster;
        const app = f?.get_wm_class() || f?.get_gtk_application_id() || '';
        const text = `${app}\n${(f?.get_title() ?? '').replaceAll('\n', ' ')}\n`;
        if (text === this._alt)
            return;
        this._alt = text;
        try {
            GLib.file_set_contents_full(DATEI, text, GLib.FileSetContentsFlags.CONSISTENT, 0o600);
        } catch (e) {
            console.error(`CadDial: ${e.message}`);
        }
    }
}
