import os
import tempfile
import sys
import traceback
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import studio as gui

def exercise():
    try:
        assert len(app.screens)>0
        print("Monitors",list(app.screens))
        app.cards[15].emit("clicked")
        assert app.cat_hint.get_visible() and app.fields["overview"].get_active()
        app.fields["overview"].set_active(False)
        assert app.save()
        check=gui.GLib.KeyFile.new()
        check.load_from_file(str(gui.OPTIONS),gui.GLib.KeyFileFlags.NONE)
        assert check.get_integer("main","overview")==0
        assert check.get_string("main","scene")=="cat"
        app.cards[16].emit("clicked")
        assert app.dog_hint.get_visible() and not app.cat_hint.get_visible()
        assert app.save()
        check.load_from_file(str(gui.OPTIONS),gui.GLib.KeyFileFlags.NONE)
        assert check.get_string("main","scene")=="dog"
        app.cards[9].emit("clicked")
        assert not app.dog_hint.get_visible()
        assert not app.cat_hint.get_visible()
        assert app.theme_row.get_visible() and not app.palette.get_visible()
        app.widgets.set_selected(2)
        app.fields["symbols"].set_value(52)
        first = next(iter(app.screens.values()))
        first.set_selected(12)
        app.inherit_all()
        assert first.get_selected()==0
        assert app.save()
        check=gui.GLib.KeyFile.new()
        check.load_from_file(str(gui.OPTIONS),gui.GLib.KeyFileFlags.NONE)
        assert check.get_integer("main","symbols")==52
        assert check.get_integer("main","widgets")==2
        assert check.get_string("main","scene")=="fjord"
        app.cards[2].emit("clicked")
        assert not app.theme_row.get_visible() and app.palette.get_visible()
        assert app.scene.get_selected()==2
        item=next(iter(app.screens.values()))
        item.set_selected(2)
        c=app.canvas
        app.stack.set_visible_child_name("art")
        c.duplicate()
        c.clear()
        c.frames[1][12][12]="@"
        c.change()
        c.frames[1][12][12]="+"
        c.undo(c.history,c.future)
        assert c.frames[1][12][12]=="@"
        assert gui.parse_art(gui.serialize(c.frames))==c.frames
        assert app.save()
        check=gui.GLib.KeyFile.new()
        check.load_from_file(str(gui.OPTIONS),gui.GLib.KeyFileFlags.NONE)
        assert check.get_string("main","scene")=="orbit"
        assert check.get_string("displays",next(iter(app.screens)))=="rain"
        assert gui.parse_art(gui.ART.read_text())==c.frames
        print("UI/round trip OK", app.window.get_width(), app.window.get_height())
        result.append(True)
    except Exception:
        traceback.print_exc()
    gui.GLib.timeout_add(450,app.quit)
    return False

with tempfile.TemporaryDirectory() as test:
    gui.CONFIG=Path(test)
    gui.OPTIONS,gui.ART=gui.CONFIG/"settings.ini",gui.CONFIG/"art.txt"
    app=gui.Studio()
    app.set_application_id("local.lumen.Test")
    result=[]
    gui.GLib.timeout_add(700,exercise)
    app.run([])
    assert result
