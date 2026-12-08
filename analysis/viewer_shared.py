"""What the two viewers share: the filter panel, the arrows and the box that sets their
length, the plot's equal scale, its redraw after a resize, and the filter's text
(docs/viewers.md).

The viewer (visualizer.py) plots a run's CSV while the search writes it. The database viewer
(db_viewer.py) plots the squish cancels of the solutions database. Both draw arrows of
Mario's position and of his velocity over the ground, its direction and its speed: the
viewer one for each bin of a run's states, the database viewer one for each row of a query's
result, which it bins with a query of its own when the rows are too many to draw. Both
filter them with the same panel. Reading a CSV, its
bins, and the port through which the search hands a run to the viewer, stay in
visualizer.py; DuckDB and the queries stay in db_viewer.py.

Nothing here imports numpy, matplotlib or tkinter at its top, since the viewer imports this
module before it knows that they are installed.
"""
import logging
import math
import re

ANGLE_TO_RADIANS = math.pi / 32768  # an SM64 angle unit
FACET_VALUES_CAP = 256  # a categorical column with more distinct values than this becomes a range (its counts would grow without bound)
SETTLE_MS = 200  # a plot is redrawn once its size, or the arrow length, has not changed for this long
ARROW_LENGTH = 0.5  # the arrow length every window starts with: an arrow begins half its speed behind Mario, as the R script drew it
FILTER_GRAMMAR = ("a term is 'column >= low', 'column <= high', 'low <= column <= high', 'column == value' or "
                  "'column in value value ...' (ranges are inclusive; a value is a number, hex included, or a "
                  "text a categorical column holds, after the column), commas or 'and' between terms")
HEX_CELL = re.compile(r"([-+]?0[xX][0-9a-fA-F]+)(?:\s*\([^()]*\))?")  # a hex cell, a name after it allowed: 0x04000440 (ACT_WALKING)

# matplotlib 3.11 (not 3.9) logs a warning at a draw on which the equal scale widens limits that
# the code or a pan set. Widening them is what the equal scale is for, and without this the
# viewer's log would gain a line at every redraw.
logging.getLogger("matplotlib.axes._base").addFilter(lambda record: not record.getMessage().startswith("Ignoring fixed"))


# ------------------------------------------------------------------------- the filter's text

def hex_number(cell):
    """A cell written in hex as a float, the name a stage may write after it in parentheses
    (Mario's action, `0x04000440 (ACT_WALKING)`) left out; ValueError otherwise."""
    match = HEX_CELL.fullmatch(cell)
    if match is None:
        raise ValueError(cell)
    return float(int(match.group(1), 16))


def number(token):
    """The token as a float, hex included, or None when it is not a number."""
    try:
        return float(int(token, 16)) if re.fullmatch(r"[-+]?0[xX][0-9a-fA-F]+", token) else float(token)
    except ValueError:
        return None


def format_number(value):
    return str(int(value)) if value == int(value) and abs(value) < 2 ** 53 else repr(value)


def parse_filter(text):
    """A filter from its text (FILTER_GRAMMAR); ValueError names the term it cannot read."""
    spec = {}
    for term in re.split(r",|\band\b", text or ""):
        if not term.strip():
            continue
        tokens = re.findall(r"<=|>=|==|!=|<|>|[^\s<>=!,]+", term)
        numbers = [number(t) for t in tokens]
        column = part = None
        if len(tokens) == 3 and tokens[1] in ("<=", ">=") and numbers[0] is None and numbers[2] is not None:
            column, part = tokens[0], {{"<=": "max", ">=": "min"}[tokens[1]]: numbers[2]}
        elif len(tokens) == 3 and tokens[1] in ("<=", ">=") and numbers[0] is not None and numbers[2] is None:
            column, part = tokens[2], {{"<=": "min", ">=": "max"}[tokens[1]]: numbers[0]}
        elif len(tokens) == 3 and tokens[1] == "==" and numbers[0] is None:
            column, part = tokens[0], {"values": {numbers[2] if numbers[2] is not None else tokens[2]}}  # a text value comes after the column
        elif len(tokens) == 3 and tokens[1] == "==" and numbers[0] is not None and numbers[2] is None:
            column, part = tokens[2], {"values": {numbers[0]}}
        elif (len(tokens) == 5 and tokens[1] == "<=" and tokens[3] == "<="
              and numbers[0] is not None and numbers[2] is None and numbers[4] is not None):
            column, part = tokens[2], {"min": numbers[0], "max": numbers[4]}
        elif len(tokens) >= 3 and tokens[1] == "in" and numbers[0] is None:
            column, part = tokens[0], {"values": {n if n is not None else t for n, t in zip(numbers[2:], tokens[2:])}}
        if column is None:
            raise ValueError(f"cannot read the filter term '{term.strip()}': {FILTER_GRAMMAR}")
        if "values" in part and not isinstance(part["values"], set):
            part["values"] = {part["values"]}
        spec.setdefault(column, {}).update(part)
    return spec


def format_filter(spec, fmt=None):
    """The filter as text the grammar reads back; fmt(column, number) writes a number the
    column's way (RunData.format: hex in a hex column), a text goes as written."""
    def n(column, value):
        return value if isinstance(value, str) else fmt(column, value) if fmt else format_number(value)
    parts = []
    for column, part in spec.items():
        if "min" in part and "max" in part:
            parts.append(f"{n(column, part['min'])} <= {column} <= {n(column, part['max'])}")
        elif "min" in part:
            parts.append(f"{column} >= {n(column, part['min'])}")
        elif "max" in part:
            parts.append(f"{column} <= {n(column, part['max'])}")
        values = sorted(part.get("values", ()), key=lambda v: (isinstance(v, str), v if isinstance(v, str) else float(v)))
        if len(values) == 1:
            parts.append(f"{column} == {n(column, values[0])}")
        elif values:
            parts.append(f"{column} in {' '.join(n(column, v) for v in values)}")
    return ", ".join(parts)


# ------------------------------------------------------------------------------------ the plot

def set_equal_scale(axes, equal):
    """One unit as long across the plot as up it, or each axis stretched to fill the plot. The
    scale is equal at every start, and an Equal scale box stretches the axes when it is
    unticked (the maintainer, 2026-12-04). Under the equal scale matplotlib widens the view
    along one axis at every draw to keep it, so a fit, a zoom box, a pan and a resize all
    keep it too."""
    axes.set_aspect("equal" if equal else "auto", adjustable="datalim")


def redraw_when_resized(canvas):
    """Redraw a Tk plot once a resize has ended, not at every step of it. matplotlib redraws
    the whole figure at each step of a drag on the window's edge or on a sash. With 100,000
    arrows or more a redraw takes 0.25 to 0.5 s, so a drag of 0.6 s made five to seven
    redraws, and the window stopped following the mouse for up to half a second at a time
    (docs/performance-changelog.md). Now the last picture stays as it is until the size has
    not changed for SETTLE_MS, and then the plot is redrawn once."""
    widget = canvas.get_tk_widget()
    pending = {}  # the last step's event, and the timer that applies it

    def step(event):
        if "timer" in pending:
            widget.after_cancel(pending["timer"])
        pending.update(event=event, timer=widget.after(SETTLE_MS, settle))

    def settle():
        del pending["timer"]
        if widget.winfo_exists():  # not a closed tab's
            canvas.resize(pending["event"])

    widget.bind("<Configure>", step)  # in place of matplotlib's own binding to canvas.resize


# ---------------------------------------------------------------------------------- the arrows

class Arrows:
    """The plot's arrows: each along a direction, from behind Mario's position to his
    position, with a dot at its tip there (the maintainer, 2026-12-08; the R script's arrows,
    and these until then, went on one unit past him, with the dot there). How far behind is
    the arrow length times the speed (ArrowLength, the maintainer, 2026-12-08): half the
    speed at the 0.5 every window starts with, where the R script's arrows began; the whole
    speed at 1, so that the arrow is as long as his velocity; at 0 no shaft is drawn, only
    the dots. The plot's x is across and its y up; a direction of 0 points across. Which direction and
    speed is the caller's: both viewers give Mario's velocity over the ground (the
    maintainer, 2026-12-07), where the arrows once showed his facing and forward speed. The
    viewer draws one for each bin of a run's states, the database viewer one for each row of
    a result, and finds the one a click picked with nearest."""

    def __init__(self, axes, picker=None):
        self.axes = axes
        self.picker = picker  # None: a click picks no arrow; True: it picks those whose shaft or dot is within 5 pixels of it (matplotlib's default for a collection)
        self.lines = None
        self.tips = None
        self.segments = None  # the last arrows drawn, for the one a click picked; at a length of 0, from the dot to the dot

    def draw(self, x, y, angle, speed, colors, autoscale, length=ARROW_LENGTH):
        """The arrows of these arrays, in place of the last: each with its colour, one for
        all or one each, from length times its speed behind its position to the position;
        with autoscale, the axes fitted to them."""
        import numpy as np
        from matplotlib.collections import LineCollection
        if length > 0:
            radians = angle * ANGLE_TO_RADIANS
            c, s = np.cos(radians), np.sin(radians)
            x0, y0 = x - speed * c * length, y - speed * s * length  # times 0.5 is exact: at 0.5 an arrow begins where it began before the box, bit for bit
        else:
            x0, y0 = x, y  # no shaft: an arrow is its dot, for fit and nearest
        segments = np.stack([np.stack([x0, y0], axis=1), np.stack([x, y], axis=1)], axis=1)
        tips = segments[:, 1]
        if self.lines is None:
            self.lines = LineCollection(segments, colors=colors, linewidths=0.4, picker=self.picker)
            self.axes.add_collection(self.lines)
            self.tips = self.axes.scatter(tips[:, 0], tips[:, 1], s=3, c=colors, linewidths=0, picker=self.picker)
        else:
            self.lines.set_segments(segments)
            self.lines.set_color(colors)
            self.tips.set_offsets(tips)
            self.tips.set_facecolor(colors)
        self.lines.set_visible(length > 0)  # hidden, the shafts take no time to draw, and a click cannot pick them
        self.segments = segments
        if autoscale:
            self.fit()

    def fit(self):
        """The axes fitted to the arrows drawn last, with a margin of 3% of their extent on each
        side, one unit at the least. Under the equal scale matplotlib widens one axis from there."""
        if self.segments is None or not len(self.segments):
            return
        points = self.segments.reshape(-1, 2)
        lo, hi = points.min(axis=0), points.max(axis=0)
        pad_x = max((hi[0] - lo[0]) * 0.03, 1.0)
        pad_y = max((hi[1] - lo[1]) * 0.03, 1.0)
        self.axes.set_xlim(lo[0] - pad_x, hi[0] + pad_x)
        self.axes.set_ylim(lo[1] - pad_y, hi[1] + pad_y)

    def clear(self):
        """No arrows: what was drawn goes (a filter, a rewritten CSV, an empty result)."""
        import numpy as np
        if self.lines is not None:
            self.lines.set_segments([])
            self.tips.set_offsets(np.empty((0, 2)))
        self.segments = None

    def nearest(self, mouse):
        """The arrow a click picked, mouse being the click's mouse event: of the arrows the
        click counts for, by their shaft or their dot, the one nearest the click on screen;
        None when it counts for none. matplotlib counts a click for a shaft only beside it,
        not past its ends, so a short shaft is hard to hit, and at a length of 0 no shaft is
        drawn: then a click counts only for the dots."""
        import numpy as np
        reached = [artist.contains(mouse)[1].get("ind", []) for artist in (self.lines, self.tips)]
        indices = np.union1d(reached[0], reached[1]).astype(int)
        if not len(indices):
            return None
        to_screen = self.axes.transData.transform
        a, b = to_screen(self.segments[indices, 0]), to_screen(self.segments[indices, 1])
        ab = b - a
        point = np.array([mouse.x, mouse.y], dtype=float)
        along = np.clip(((point - a) * ab).sum(axis=1) / np.maximum((ab * ab).sum(axis=1), 1e-12), 0.0, 1.0)
        distance = ((a + along[:, None] * ab - point) ** 2).sum(axis=1)
        return int(indices[np.argmin(distance)])


class ArrowLength:
    """The Arrow length box in a window's bar: how far behind Mario's position an arrow
    begins, as a share of his speed (Arrows; the maintainer, 2026-12-08: at 1 an arrow is as
    long as his velocity, at 0 only the dots are drawn, and at the start an arrow begins where
    it began before the box). It is ARROW_LENGTH at every start and is not saved, as
    the Autoscale and Equal scale boxes are not. Its up and down buttons step it by 0.1 from 0
    to 1, and a number typed in is applied with Enter: any number of 0 or more. A change is
    passed to on_change(length) once the box has not changed for SETTLE_MS, so that a button
    held down redraws the plot once, not at every step: a redraw of 200,000 arrows takes up
    to 1.2 seconds. A typed entry that is not such a number is refused: say(text) gives the
    reason, and the box goes back to the length the arrows are drawn at."""

    def __init__(self, parent, on_change, say):
        import tkinter as tk
        self.on_change = on_change
        self.say = say
        self.value = ARROW_LENGTH  # the length the arrows are drawn at
        self.pending = None  # the timer that applies the box's latest number, and that number
        self.frame = tk.Frame(parent)  # the caller packs it
        tk.Label(self.frame, text="Arrow length").pack(side=tk.LEFT, padx=(0, 2))
        self.text = tk.StringVar(value=format_number(ARROW_LENGTH))
        self.box = tk.Spinbox(self.frame, from_=0, to=1, increment=0.1, width=5, textvariable=self.text, command=self.changed)
        self.box.pack(side=tk.LEFT)
        self.box.bind("<Return>", lambda event: self.changed())

    def changed(self):
        """The box changed, by a button or by Enter: its number is applied once the box has
        been still for SETTLE_MS."""
        if self.pending is not None:
            self.box.after_cancel(self.pending[0])
            self.pending = None
        text = self.text.get().strip()
        value = number(text)
        if value is None or not math.isfinite(value) or value < 0:
            self.text.set(format_number(self.value))
            self.say(f"The arrow length is a number of 0 or more, not '{text}'.")
            return
        self.pending = (self.box.after(SETTLE_MS, self.settle), value)

    def settle(self):
        value = self.pending[1]
        self.pending = None
        if value != self.value:
            self.value = value
            self.on_change(value)


# ---------------------------------------------------------------------------- the filter panel

class FilterPanel:
    """The filters beside a plot, in the manner of a shop's facets: a section per column, in
    the data's order. A categorical column has a checkbox per value with the number of rows
    holding it that the filter on every other column passes (checked values pass; none
    checked passes every row); every other has a min and a max box, applied with Enter,
    under the least and greatest value among the rows the whole filter passes, the column's
    own bounds included (the maintainer, 2026-12-07). The filters in force are listed at the
    top, each with a button that drops it.
    Every change hands the whole filter to on_change, which returns the message when it is
    refused; the panel shows that and bad entries itself.

    The data it shows has:
    - filter: the filter in force, column -> {"min", "max", "values"} with the keys in force;
      "values" are the texts of the checked boxes;
    - facets(): per column, in order, (name, value text -> rows holding it, or None for a
      range, the least value, the greatest), the counts over the rows the filter on every
      other column passes and the range over the rows the whole filter passes;
    - facet_order(name): the sort key of a categorical column's value texts;
    - format(name, value): a value as the column shows it;
    - parse_bound(name, text): a bound typed into a box as a value, None when it is not one;
    - describe(name, part): one column's filter as the list at the top shows it;
    - overflowed: the categorical columns shown as ranges, past FACET_VALUES_CAP values."""

    WIDTH = 300

    def __init__(self, parent, data, on_change):
        import tkinter as tk
        from tkinter import ttk
        self.tk = tk
        self.data = data
        self.on_change = on_change
        self.frame = tk.Frame(parent, width=self.WIDTH)
        self.head = tk.Frame(self.frame)
        self.head.pack(fill=tk.X, padx=6, pady=(6, 0))
        tk.Label(self.head, text="Filters", font=("TkDefaultFont", 10, "bold")).pack(side=tk.LEFT)
        self.clear_all = tk.Button(self.head, text="Clear all", state=tk.DISABLED, command=lambda: self.change({}))
        self.clear_all.pack(side=tk.RIGHT)
        self.active = tk.Frame(self.frame)  # the filters in force, a line each; packed under the head only while there are any
        self.message = tk.Label(self.frame, text="", fg="firebrick", anchor="w", justify=tk.LEFT, wraplength=self.WIDTH - 12)
        self.separator = ttk.Separator(self.frame, orient=tk.HORIZONTAL)  # the message, when there is one, packs above this
        self.separator.pack(fill=tk.X, padx=6, pady=(4, 0))
        body = tk.Frame(self.frame)  # the sections scroll
        body.pack(fill=tk.BOTH, expand=True)
        self.canvas = tk.Canvas(body, highlightthickness=0, width=self.WIDTH)
        scrollbar = ttk.Scrollbar(body, orient=tk.VERTICAL, command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=scrollbar.set)
        scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.canvas.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        self.inner = tk.Frame(self.canvas)
        self.window = self.canvas.create_window((0, 0), window=self.inner, anchor="nw")
        self.inner.bind("<Configure>", lambda event: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
        self.canvas.bind("<Configure>", lambda event: self.canvas.itemconfigure(self.window, width=event.width))
        self.placeholder = tk.Label(self.inner, text="the columns appear with the first rows", fg="gray")
        self.placeholder.pack(anchor="w", padx=6, pady=6)
        self.sections = {}  # column -> its widgets and what they show
        self.shown_filter = None  # the filter the list at the top shows

    def contains(self, x_root, y_root):
        """Whether the screen point is over the panel (the wheel scrolls it then)."""
        widget = self.frame.winfo_containing(x_root, y_root)
        while widget is not None:
            if widget is self.frame:
                return True
            widget = widget.master
        return False

    def scroll(self, event):
        self.canvas.yview_scroll(-1 if event.num == 4 or event.delta > 0 else 1, "units")

    def say(self, text):
        """The message under the filters in force, taking space only while there is one."""
        self.message.config(text=text)
        if text:
            self.message.pack(fill=self.tk.X, padx=6, before=self.separator)
        else:
            self.message.pack_forget()

    def refresh(self):
        """Match the panel to the data: the columns, their values and counts, the ranges seen,
        and the controls to the filter in force (a box being typed in is left alone)."""
        data = self.data
        facets = data.facets()
        if not facets:
            return
        if self.placeholder is not None:
            self.placeholder.destroy()
            self.placeholder = None
        for name, counts, lo, hi in facets:
            kind = "values" if counts is not None else "range"
            section = self.sections.get(name)
            if section is None:
                section = self.sections[name] = self._section(name)
            if section["kind"] != kind or (kind == "values" and section["rows"].keys() != counts.keys()):
                self._build(section, name, kind, counts, data.facet_order(name))
            part = data.filter.get(name, {})
            if kind == "values":
                chosen = part.get("values") or ()
                numbers = {v for v in chosen if not isinstance(v, str)}
                texts = {v for v in chosen if isinstance(v, str)}
                for text, (var, check) in section["rows"].items():
                    value = number(text)
                    if value is None and HEX_CELL.fullmatch(text):
                        value = hex_number(text)  # a hex cell with a name: ticked by a filter on its value too
                    var.set(text in texts or (value is not None and value in numbers))
                    check.config(text=f"{text}   {counts[text]:,}")  # as the data writes it: a text, hex, a number
            else:
                hint = f"seen {data.format(name, lo)} to {data.format(name, hi)}" if lo is not None else ""
                if name in data.overflowed:
                    hint = f"over {FACET_VALUES_CAP} distinct values, so a range; {hint}"
                section["hint"].config(text=hint)
                bounds = (part.get("min"), part.get("max"))
                if bounds != section["shown"]:
                    for key, bound in zip(("min", "max"), bounds):
                        section[key].set("" if bound is None else bound if isinstance(bound, str) else format_number(bound))
                    section["shown"] = bounds
        if data.filter != self.shown_filter:
            self._list_active()

    def _section(self, name):
        tk = self.tk
        frame = tk.Frame(self.inner)
        frame.pack(fill=tk.X, padx=6, pady=(6, 0))
        tk.Label(frame, text=name, font=("TkDefaultFont", 9, "bold"), anchor="w").pack(fill=tk.X)
        body = tk.Frame(frame)
        body.pack(fill=tk.X)
        return {"kind": None, "body": body, "rows": {}, "min": None, "max": None, "shown": None, "hint": None}

    def _build(self, section, name, kind, counts, order=None):
        """The section's controls for its kind: a checkbox per value, or the min and max boxes."""
        tk = self.tk
        for child in section["body"].winfo_children():
            child.destroy()
        section.update(kind=kind, rows={}, min=None, max=None, shown=None, hint=None)
        if kind == "values":
            if not counts:
                tk.Label(section["body"], text="no values yet", fg="gray", anchor="w").pack(fill=tk.X)
            for text in sorted(counts, key=order):
                var = tk.BooleanVar(value=False)
                check = tk.Checkbutton(section["body"], variable=var, anchor="w", command=lambda n=name: self._values_changed(n))
                check.pack(fill=tk.X)
                section["rows"][text] = (var, check)
            return
        row = tk.Frame(section["body"])
        row.pack(fill=tk.X)
        for key in ("min", "max"):
            section[key] = tk.StringVar()
            tk.Label(row, text=key).pack(side=tk.LEFT, padx=(0, 2))
            entry = tk.Entry(row, textvariable=section[key], width=11)
            entry.pack(side=tk.LEFT, padx=(0, 8))
            entry.bind("<Return>", lambda event, n=name: self._range_changed(n))
        section["hint"] = tk.Label(section["body"], text="", fg="gray", anchor="w")
        section["hint"].pack(fill=tk.X)

    def _values_changed(self, name):
        chosen = {text for text, (var, _) in self.sections[name]["rows"].items() if var.get()}  # the values as written
        self._update(name, values=chosen or None)

    def _range_changed(self, name):
        bounds = {"min": None, "max": None}
        for key in bounds:
            text = self.sections[name][key].get().strip()
            if text:
                bounds[key] = self.data.parse_bound(name, text)
                if bounds[key] is None:
                    self.say(f"{name}: '{text}' is not a number")
                    return
        self._update(name, **bounds)

    def _update(self, name, **changes):
        """The column's part of the filter with these keys set (None drops one), applied."""
        part = dict(self.data.filter.get(name, {}))
        for key, value in changes.items():
            if value is None:
                part.pop(key, None)
            else:
                part[key] = value
        spec = dict(self.data.filter)
        if part:
            spec[name] = part
        else:
            spec.pop(name, None)
        self.change(spec)

    def change(self, spec):
        self.say(self.on_change(spec) or "")
        self.refresh()  # a refused change puts the controls back

    def _list_active(self):
        tk = self.tk
        for child in self.active.winfo_children():
            child.destroy()
        spec = self.data.filter
        for name, part in spec.items():
            row = tk.Frame(self.active)
            row.pack(fill=tk.X, pady=1)
            tk.Button(row, text="✕", padx=4, pady=0, command=lambda n=name: self._update(n, min=None, max=None, values=None)).pack(side=tk.LEFT)
            tk.Label(row, text=self.data.describe(name, part), anchor="w", justify=tk.LEFT,
                     wraplength=self.WIDTH - 40).pack(side=tk.LEFT, padx=(4, 0))
        if spec:
            self.active.pack(fill=tk.X, padx=6, after=self.head)
        else:
            self.active.pack_forget()  # an emptied frame would keep its last height
        self.clear_all.config(state=tk.NORMAL if spec else tk.DISABLED)
        self.shown_filter = {name: dict(part) for name, part in spec.items()}
