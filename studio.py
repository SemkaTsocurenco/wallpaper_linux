#!/usr/bin/python3
import math
import tempfile
import os
from pathlib import Path
import subprocess
import sys
import gi

gi.require_version("Gtk", "4.0")
gi.require_version("Adw", "1")
from gi.repository import Adw, Gdk, Gio, GLib, Gtk

ROOT = Path(__file__).resolve().parent
ENGINE = ROOT / "lumen"
if not ENGINE.exists():
    ENGINE = ROOT / "build/lumen"
CONFIG = Path(GLib.get_user_config_dir()) / "lumen"
OPTIONS = CONFIG / "settings.ini"
ART = CONFIG / "art.txt"
UNIT = "lumen-wallpaper.service"
MODES = ["wave", "rain", "orbit", "landscape", "art", "video", "ascii-video", "lua", "glsl", "fjord", "neon", "singularity", "metropolis", "blossom", "saturn", "cat", "dog"]
NAMES = ["Волна", "Дождь", "Орбита", "Закат", "Мой рисунок", "Видео", "Видео в ASCII", "Сценарий Lua", "Шейдер GLSL", "Северное озеро", "Неоновый берег", "Горизонт событий", "Ночной ливень", "Сакура", "Кольца Сатурна", "ASCII-кот", "Кавалер Бленхейм"]
COLS, ROWS = 80, 24
WELCOME = "\n" * 11 + " " * 32 + "*   L U M E N   *"
CSS = b"""
window {background: #10161f; color: #ecf2fb;}
headerbar, .bar {background: #151d29; color: #f0f3f8;}
.cardbox {background: #192330; border-radius: 14px; padding: 14px;}
.scene {padding: 5px; border: 2px solid transparent; background: #192330; border-radius: 14px;}
.scene:checked {border-color: #57d8cd; background: #203841;}
.scene:hover {background: #263545;}
.scene picture {border-radius: 9px;}
.selected {color:#7ee6d7;}
button.suggested-action {background: #62ddc9; color:#10232a; font-weight:bold;}
button.suggested-action:hover {background: #96f2de;}
switch:checked, scale highlight {background: #34998c;}
.canvas { background: #060e18; }
"""
def row(spacing=10):
    return Gtk.Box(spacing=spacing, valign=Gtk.Align.CENTER)

def column(spacing=12):
    return Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=spacing)

def margin(widget, n):
    for side in ("top", "bottom", "start", "end"):
        getattr(widget, "set_margin_" + side)(n)
    return widget

def label(text, style="", expand=False):
    item = Gtk.Label(label=text, xalign=0, hexpand=expand)
    if style:
        item.add_css_class(style)
    return item

def button(text, fn, style=None):
    item = Gtk.Button(label=text)
    item.connect("clicked", lambda *_: fn())
    if style:
        item.add_css_class(style)
    return item

def combo(names, active):
    item = Gtk.DropDown.new_from_strings(names)
    item.set_selected(active)
    return item

def service(*args):
    return subprocess.run(["systemctl", "--user", *args, UNIT], capture_output=True, text=True, timeout=6)

def store(path, text):
    path.parent.mkdir(exist_ok=True, parents=True)
    GLib.file_set_contents(str(path), text.encode("utf-8"))

def parse_art(text):
    result = []
    for frame in text.split("\n\f\n")[:64]:
        lines = frame.split("\n")
        result.append([list("".join(c if 32 <= ord(c) <= 126 else " " for c in line[:COLS]).ljust(COLS))
                       for line in (lines + [""] * ROWS)[:ROWS]])
    return result

def serialize(frames):
    return "\n\f\n".join("\n".join("".join(line).rstrip() for line in frame) for frame in frames) + "\n"

class Canvas:
    def __init__(self, studio):
        self.studio = studio
        self.frames = parse_art(ART.read_text() if ART.exists() else WELCOME)
        self.index = 0
        self.history, self.future = [], []
        self.root = margin(column(10), 18)
        tools = row()
        self.root.append(tools)
        tools.append(label("Кисть", "heading"))
        self.brush = Gtk.Entry(max_length=1, width_chars=2, text="*")
        tools.append(self.brush)
        for char in "#@+.~":
            tools.append(button(char, lambda c=char: self.brush.set_text(c)))
        tools.append(label("ПКМ стирает", "dim-label", True))
        tools.append(button("Назад", lambda: self.undo(self.history, self.future)))
        tools.append(button("Вернуть", lambda: self.undo(self.future, self.history)))
        tools.append(button("Очистить", self.clear))
        self.area = Gtk.DrawingArea(content_width=720, content_height=345, vexpand=True, hexpand=True)
        self.area.set_draw_func(self.draw)
        self.area.add_css_class("canvas")
        self.root.append(self.area)
        for key in [1, 3]:
            drag = Gtk.GestureDrag(button=key)
            drag.connect("drag-begin", self.begin, key)
            drag.connect("drag-update", self.move)
            self.area.add_controller(drag)
        frames = row()
        self.root.append(frames)
        self.frame_label = label("")
        frames.append(button("‹", lambda: self.select(self.index - 1)))
        frames.append(self.frame_label)
        frames.append(button("›", lambda: self.select(self.index + 1)))
        frames.append(button("Копия кадра", self.duplicate))
        frames.append(button("Удалить", self.delete))
        frames.append(label("Кадров/с", "dim-label", True))
        self.rate = Gtk.SpinButton.new_with_range(1, 15, 1)
        self.rate.set_value(studio.num("animation", 4))
        frames.append(self.rate)
        self.overlay = Gtk.CheckButton(label="Поверх сцен", active=bool(studio.num("overlay", 0)))
        frames.append(self.overlay)
        self.select(0)
        footer = row()
        footer.append(label("80 × 24  ·  печатные символы ASCII  ·  до 64 кадров", "dim-label", True))
        footer.append(button("Сделать основной сценой", self.use))
        self.root.append(footer)

    def use(self):
        self.studio.scene.set_selected(4)
        self.studio.apply()

    def select(self, index):
        self.index = index % len(self.frames)
        self.frame_label.set_text(f"Кадр {self.index+1} / {len(self.frames)}")
        self.area.queue_draw()

    def state(self):
        return serialize(self.frames), self.index

    def change(self):
        self.history.append(self.state())
        self.history = self.history[-50:]
        self.future.clear()

    def undo(self, source, dest):
        if source:
            dest.append(self.state())
            text, index = source.pop()
            self.frames = parse_art(text)
            self.select(index)

    def clear(self):
        self.change()
        self.frames[self.index] = parse_art("")[0]
        self.area.queue_draw()

    def duplicate(self):
        if len(self.frames) < 64:
            self.change()
            self.frames.insert(self.index+1, [r.copy() for r in self.frames[self.index]])
            self.select(self.index+1)

    def delete(self):
        if len(self.frames) > 1:
            self.change()
            self.frames.pop(self.index)
            self.select(min(self.index, len(self.frames)-1))

    def geometry(self):
        w, h = self.area.get_width(), self.area.get_height()
        unit = min(w/COLS, h/(ROWS*1.8))
        return unit, (w-COLS*unit)/2, (h-ROWS*1.8*unit)/2

    def draw(self, area, cr, width, height):
        u, left, top = self.geometry()
        cr.translate(left, top)
        cr.set_source_rgb(.092, .16, .21)
        cr.set_line_width(.6)
        for x in range(COLS+1):
            cr.move_to(x*u, 0)
            cr.line_to(x*u, ROWS*1.8*u)
        for y in range(ROWS+1):
            cr.move_to(0, y*1.8*u)
            cr.line_to(COLS*u, y*1.8*u)
        cr.stroke()
        cr.select_font_face("DejaVu Sans Mono")
        cr.set_font_size(u * 1.53)
        cr.set_source_rgb(.98, .78, .43)
        for y, line in enumerate(self.frames[self.index]):
            for x, c in enumerate(line):
                if c != " ":
                    cr.move_to(x*u, (y*1.8+1.4)*u)
                    cr.show_text(c)

    def cell(self, x, y):
        u, left, top = self.geometry()
        return math.floor((x-left)/u), math.floor((y-top)/(1.8*u))

    def begin(self, drag, x, y, key):
        self.change()
        self.start = (x, y)
        self.last = self.cell(x, y)
        c = self.brush.get_text() or " "
        self.char = " " if key == 3 else c if 32 <= ord(c) < 127 else "*"
        self.move(drag, 0, 0)

    def move(self, drag, dx, dy):
        x, y = self.cell(self.start[0]+dx, self.start[1]+dy)
        a, b = self.last
        steps = max(1, abs(x-a), abs(y-b))
        for i in range(steps+1):
            col, line = round(a+(x-a)*i/steps), round(b+(y-b)*i/steps)
            if 0 <= col < COLS and 0 <= line < ROWS:
                self.frames[self.index][line][col] = self.char
        self.last = (x, y)
        self.area.queue_draw()

class Studio(Adw.Application):
    def __init__(self):
        super().__init__(application_id="local.lumen.Studio")
        self.cfg = GLib.KeyFile.new()
        if OPTIONS.exists():
            self.cfg.load_from_file(str(OPTIONS), GLib.KeyFileFlags.NONE)
        self.fields, self.screens, self.cards = {}, {}, {}
        self.window = None
        self.preview_process = None
        self.temp = tempfile.TemporaryDirectory(prefix="lumen-preview-")

    def read(self, key, fallback="", group="main"):
        try:
            return self.cfg.get_string(group, key)
        except GLib.Error:
            return fallback

    def num(self, key, fallback):
        try:
            return int(self.read(key, str(fallback)))
        except ValueError:
            return fallback

    def do_activate(self):
        if self.window:
            self.window.present()
            return
        Adw.StyleManager.get_default().set_color_scheme(Adw.ColorScheme.FORCE_DARK)
        css = Gtk.CssProvider()
        css.load_from_data(CSS)
        Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), css, 600)
        self.window = Adw.ApplicationWindow(application=self, title="Lumen", default_width=990, default_height=740)
        self.window.set_icon_name("local.lumen.Studio")
        outer = column(0)
        self.toasts = Adw.ToastOverlay(child=outer)
        self.window.set_content(self.toasts)
        top = Adw.HeaderBar()
        self.stack = Gtk.Stack(vexpand=True, hhomogeneous=False, vhomogeneous=False)
        self.stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        switcher = Gtk.StackSwitcher(stack=self.stack)
        top.set_title_widget(switcher)
        top.pack_start(label("L U M E N", "heading"))
        outer.append(top)
        outer.append(self.stack)
        scenes = margin(column(12), 18)
        scroll = Gtk.ScrolledWindow(child=scenes, hscrollbar_policy=Gtk.PolicyType.NEVER)
        self.stack.add_titled(scroll, "scenes", "Сцены")
        self.canvas = Canvas(self)
        self.stack.add_titled(self.canvas.root, "art", "Рисование")
        settings = margin(column(14), 22)
        self.stack.add_titled(settings, "settings", "Настройки")
        for i in [16, 15, 12, 13, 14, 9, 10, 11, 0, 1, 2, 3]:
            if i in (0, 14, 16):
                gallery = Gtk.Box(spacing=10, homogeneous=True)
                scenes.append(gallery)
            name = NAMES[i]
            card = Gtk.ToggleButton()
            card.add_css_class("scene")
            box = column(6)
            img = Gtk.Picture.new_for_filename(str(ROOT / "assets" / (MODES[i]+".png")))
            img.set_can_shrink(True)
            img.set_size_request(138, 100 if i >= 9 else 68)
            img.set_content_fit(Gtk.ContentFit.COVER)
            box.append(img)
            box.append(margin(label(name, "heading"), 6))
            card.set_child(box)
            card.connect("clicked", self.pick, i)
            gallery.append(card)
            self.cards[i] = card
        selected = self.read("scene", "wave")
        self.scene = combo(NAMES, MODES.index(selected) if selected in MODES else 0)
        self.scene.connect("notify::selected", self.mark)
        self.files = {k:self.read(k, str(ROOT/"examples"/example) if example else "")
                      for k,example in (("lua","tide.lua"),("glsl","spiral.glsl"),("video",""))}
        panel = column(12)
        panel.add_css_class("cardbox")
        scenes.append(panel)
        choice = row()
        choice.append(label("Основная сцена", "heading", True))
        choice.append(self.scene)
        self.palette = combo(["Лазурь и янтарь", "Сирень", "Нефрит", "Медь"], self.num("palette", 0))
        choice.append(self.palette)
        panel.append(choice)
        self.theme_row = row()
        self.theme_row.append(label("Часы", "heading"))
        self.widgets = combo(["Скрыты", "Время и дата", "Время, дата, CPU и RAM"], self.num("widgets", 1))
        self.theme_row.append(self.widgets)
        self.theme_row.append(label("Доля ASCII, %", "heading"))
        amount = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 100, 1)
        amount.set_value(self.num("symbols",24))
        amount.set_draw_value(True)
        amount.set_digits(0)
        amount.set_hexpand(True)
        self.fields["symbols"] = amount
        self.theme_row.append(amount)
        panel.append(self.theme_row)
        self.cat_hint = label("Котёнок сам гуляет и ловит светлячков. Включи реакцию на курсор в настройках, чтобы погладить его по голове.", "dim-label")
        self.cat_hint.set_wrap(True)
        panel.append(self.cat_hint)
        self.dog_hint = label("Кавалер-кинг-чарльз-спаниель окраса бленхейм. Веди курсором по лугу, чтобы щенок побежал за ним, или погладь его по голове.", "dim-label")
        self.dog_hint.set_wrap(True)
        panel.append(self.dog_hint)
        self.inputs = {}
        for key, title in (("video","Видео"),("lua","Lua"),("glsl","GLSL")):
            target = row()
            target.append(label(title, "heading"))
            path = label(Path(self.files[key]).name or "Выберите локальный файл", "dim-label", True)
            path.set_ellipsize(3)
            target.append(path)
            target.append(button("Выбрать файл", lambda k=key: self.choose(k)))
            self.inputs[key] = (target,path)
            panel.append(target)
        heading = row()
        heading.append(label("Мониторы", "title-3", True))
        heading.append(button("Основная на всех экранах", self.inherit_all))
        scenes.append(heading)
        monitors = Gtk.Box(spacing=10, homogeneous=True)
        for screen in Gdk.Display.get_default().get_monitors():
            name = screen.get_connector()
            if not name:
                continue
            rect = screen.get_geometry()
            group = column(8)
            group.add_css_class("cardbox")
            group.append(label(f"{name}   ·   {rect.width} × {rect.height}", "heading"))
            mode = self.read(name, "", "displays")
            selector = combo(["Основная"]+NAMES, 1+MODES.index(mode) if mode in MODES else 0)
            selector.connect("notify::selected", self.mark)
            self.screens[name] = selector
            group.append(selector)
            monitors.append(group)
        scenes.append(monitors)
        self.mark()
        settings.append(label("Движение и события", "title-1"))
        prefs = column(12)
        prefs.add_css_class("cardbox")
        settings.append(prefs)
        for key, title, low, high, default in [("fps","Частота кадров",1,60,30),("speed","Скорость сцены, %",10,300,100)]:
            control = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, low, high, 1)
            control.set_value(self.num(key,default))
            control.set_draw_value(True)
            control.set_digits(0)
            control.set_size_request(360, -1)
            self.fields[key] = control
            group = row()
            group.append(label(title,"heading",True))
            group.append(control)
            prefs.append(group)
        for key,title,default in [
            ("autopause","Приостанавливать за развёрнутыми и полноэкранными окнами",1),
            ("cursor","Реагировать на курсор, включая игру с питомцами",1),
            ("overview","Показывать кадр из Lumen в обзоре GNOME (Super)",1),
            ("system","Учитывать загрузку процессора и памяти",1),
            ("audio","Реагировать на громкость системного звука",0)]:
            group = row()
            group.append(label(title,"",True))
            item = Gtk.Switch(active=bool(self.num(key,default)),valign=Gtk.Align.CENTER)
            group.append(item)
            prefs.append(group)
            self.fields[key] = item
        auto = row()
        auto.add_css_class("cardbox")
        auto.append(label("Запускать обои при входе в сеанс Xorg", "heading", True))
        self.auto = Gtk.Switch(active=service("is-enabled").returncode==0, valign=Gtk.Align.CENTER)
        auto.append(self.auto)
        settings.append(auto)
        settings.append(label("Кнопка «Применить» сохраняет изменения и запускает обои.", "dim-label"))
        bottom = row()
        bottom.add_css_class("bar")
        self.status = label("", "selected", True)
        bottom.append(margin(self.status, 14))
        self.pause_btn = button("Пауза", self.pause)
        self.stop_btn = button("Остановить", self.stop)
        bottom.append(self.pause_btn)
        bottom.append(self.stop_btn)
        bottom.append(button("Предпросмотр", self.preview))
        bottom.append(margin(button("Применить", self.apply, "suggested-action"), 10))
        outer.append(bottom)
        self.refresh()
        GLib.timeout_add_seconds(4,self.refresh)
        self.window.present()

    def inherit_all(self):
        for selector in self.screens.values():
            selector.set_selected(0)

    def pick(self, card, index):
        self.scene.set_selected(index)
        self.mark()

    def mark(self, *_):
        selected = self.scene.get_selected()
        for i, card in self.cards.items():
            card.set_active(selected==i)
        active = {selected} | {s.get_selected()-1 for s in self.screens.values()}
        self.cat_hint.set_visible(15 in active)
        self.dog_hint.set_visible(16 in active)
        self.theme_row.set_visible(any(index >= 9 for index in active))
        self.palette.set_visible(any(0 <= index < 9 for index in active))
        for key, (group, _) in self.inputs.items():
            group.set_visible(bool(active.intersection({"video":{5,6},"lua":{7},"glsl":{8}}[key])))

    def choose(self, key):
        dialog = Gtk.FileDialog(title="Выберите локальный файл")
        def chosen(source, result):
            try:
                path = source.open_finish(result).get_path()
                if path:
                    self.files[key] = path
                    self.inputs[key][1].set_text(Path(path).name)
            except GLib.Error:
                pass
        dialog.open(self.window, None, chosen)

    def toast(self, text):
        self.toasts.add_toast(Adw.Toast(title=text))

    def save(self, preview=False):
        for key, (target, _) in self.inputs.items():
            if target.get_visible() and not Path(self.files[key]).is_file():
                self.toast("Выберите файл для сцены")
                return False
        for key, value in self.files.items():
            self.cfg.set_string("main", key, value)
        mode = MODES[self.scene.get_selected()]
        if preview and self.stack.get_visible_child_name()=="art" and not self.canvas.overlay.get_active():
            mode = "art"
        self.cfg.set_string("main", "scene", mode)
        self.cfg.set_integer("main","palette",self.palette.get_selected())
        self.cfg.set_integer("main","widgets",self.widgets.get_selected())
        self.cfg.set_integer("main","animation",self.canvas.rate.get_value_as_int())
        self.cfg.set_integer("main","overlay",int(self.canvas.overlay.get_active()))
        for key, item in self.fields.items():
            v=item.get_active() if isinstance(item, Gtk.Switch) else item.get_value()
            self.cfg.set_integer("main",key,int(v))
        for key, item in self.screens.items():
            i=item.get_selected()
            if i:
                self.cfg.set_string("displays",key,MODES[i-1])
            elif self.read(key,"","displays"):
                self.cfg.remove_key("displays",key)
        destination = Path(self.temp.name) if preview else CONFIG
        store(destination/"art.txt",serialize(self.canvas.frames))
        store(destination/"settings.ini",self.cfg.to_data()[0])
        return True

    def preview(self):
        saved = self.cfg
        self.cfg = GLib.KeyFile.new()
        self.cfg.set_integer("main","pause",0)
        if self.save(preview=True):
            if self.preview_process and self.preview_process.poll() is None:
                self.preview_process.terminate()
            self.preview_process = subprocess.Popen([str(ENGINE),"--preview"],
                env={**os.environ,"LUMEN_CONFIG":self.temp.name})
        self.cfg = saved

    def refresh(self):
        active = service("is-active").returncode == 0
        paused = bool(self.num("pause",0))
        self.status.set_text("На паузе" if active and paused else "Обои включены" if active else "Обои выключены")
        self.pause_btn.set_label("Продолжить" if paused else "Пауза")
        self.pause_btn.set_sensitive(active)
        self.stop_btn.set_sensitive(active)
        return True

    def run_service(self, verb):
        result = service(verb)
        if result.returncode:
            self.toast(result.stderr.strip()[:160] or "Не удалось изменить состояние обоев")
        self.refresh()
        return result.returncode==0

    def apply(self):
        previous = self.num("pause",0)
        self.cfg.set_integer("main","pause",0)
        if self.save():
            if self.auto.get_active() != (service("is-enabled").returncode==0):
                self.run_service("enable" if self.auto.get_active() else "disable")
            if self.run_service("reload-or-restart"):
                self.toast("Обои применены")
        else:
            self.cfg.set_integer("main","pause",previous)

    def pause(self):
        self.cfg.set_integer("main","pause",1-self.num("pause",0))
        store(OPTIONS,self.cfg.to_data()[0])
        self.run_service("reload")

    def stop(self):
        self.run_service("stop")

if __name__ == "__main__":
    sys.exit(Studio().run(sys.argv))
