"""What the two viewers share: the filter panel, the arrows, the box that sets their length
and the buttons that choose what they show, the plot's equal scale, its redraw after a
resize, and the filter's text (docs/viewers.md).

The viewer (visualizer.py) plots a run's CSV while the search writes it. The database viewer
(db_viewer.py) plots the squish cancels of the solutions database. Both draw arrows of
Mario's position and of a direction and a speed, his facing and forward speed or his
velocity over the ground (ArrowSource): the
viewer one for each bin of a run's states, the database viewer one for each row of a query's
result, which it bins with a query of its own when the rows are too many to draw. Both
filter them with the same panel. Reading a CSV, its
bins, and the port through which the search hands a run to the viewer, stay in
visualizer.py; DuckDB and the queries stay in db_viewer.py.

Nothing here imports numpy, matplotlib or tkinter at its top, since the viewer imports this
module before it knows that they are installed.
"""
import functools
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

HEAD_LENGTH = 6.0  # points from an arrowhead's tip to its base, where the shaft ends: the longest a head is
HEAD_WIDTH = 4.5  # points across the base of a head that long; a shorter head has the same shape
HEAD_SHARE = 1 / 3  # a head is this share of its arrow's length on the screen, from the shortest head to HEAD_LENGTH
HEAD_SEEN = 3.0  # points: no head is shorter, at any zoom; a shorter one is too small to see (about the ink of the dot the heads replaced)
HEAD_LEAST = 1.0  # points times the zoom: the shortest head once that is more than HEAD_SEEN, zoomed in over 3 times
SHAFT_WIDTH = 0.4  # points


@functools.lru_cache(maxsize=None)
def arrow_part_type():
    """ArrowPart, defined at its first use, since this module imports no matplotlib at its top."""
    import numpy as np
    from matplotlib.collections import Collection
    from matplotlib.path import Path
    from matplotlib.transforms import IdentityTransform

    class ArrowPart(Collection):
        """One part of every arrow: all the shafts, or all the heads. The part has one shape,
        in points: a head is a triangle with its tip at (0, 0), pointing along x, and a
        shaft is a line from (0, 0) to (1, 0). At every draw each arrow gets a transform of
        its own, worked out from the plot's scale at that moment. It turns the shape the way
        the arrow points on the screen and moves it to the arrow's place there; a shaft's
        transform also stretches the line from the head's base to where the arrow begins,
        or for a negative speed from the head's tip, ahead of the head.

        So a head's tip is exactly on Mario's position, and the head points along the
        arrow's direction at any zoom, with Equal scale unticked or an axis inverted too. A
        head is a third of its arrow's length on the screen, at most HEAD_LENGTH points
        (place).
        matplotlib's EllipseCollection draws with transforms set at each draw in the same
        way."""

        def __init__(self, head, picker, zoom):
            if head:
                super().__init__(edgecolors="none", linewidths=0, picker=picker, zorder=2)
                self._paths = [Path([(0.0, 0.0), (-HEAD_LENGTH, HEAD_WIDTH / 2), (-HEAD_LENGTH, -HEAD_WIDTH / 2), (0.0, 0.0)],
                                    closed=True)]
            else:
                # Not snapped: matplotlib would move a shaft that lies along an axis to the
                # nearest pixel, half a pixel off its head's middle.
                super().__init__(facecolors="none", linewidths=SHAFT_WIDTH, picker=picker, zorder=2, snap=False)
                self._paths = [Path([(0.0, 0.0), (1.0, 0.0)])]
            self.set_transform(IdentityTransform())  # each arrow's transform takes the shape to pixels on its own
            self.head = head
            self.zoom = zoom  # Arrows.zoom, which the two parts share
            # The positions, the directions as unit vectors, the arrows' lengths, in the
            # plot's units, and which arrows are of a negative speed; the heads have None for
            # the lengths at an arrow length of 0.
            self.arrows = None

        def set_arrows(self, tips, direction, length, backward, colors):
            self.arrows = (tips, direction, length, backward)
            self._transforms = np.zeros((len(tips), 3, 3))  # filled in at each draw by place()
            self._transforms[:, 2, 2] = 1.0
            self.set_offsets(np.zeros((len(tips), 2)))  # matplotlib draws the shape once per offset; the place is in the transform
            if self.head:
                self.set_facecolor(colors)
            else:
                self.set_edgecolor(colors)
            self.stale = True

        def draw(self, renderer):
            if not self.get_visible() or self.arrows is None or not len(self.arrows[0]):
                return
            self.place(renderer.points_to_pixels(1.0), self.zoomed())
            if self.head and len(self.get_facecolor()) == 1:
                self.fill_as_one(renderer)
                self.stale = False  # as a collection's own draw leaves it
            else:
                super().draw(renderer)

        def zoomed(self):
            """How many times the plot is zoomed in since the view the window set last
            (Arrows.view_set): 1 at that view, 2 once a length on the screen is twice as long,
            0.5 once it is half as long. Zoomed in over 3 times, the shortest head is
            HEAD_LEAST points long times this factor, so that it grows with the plot as it is
            zoomed in, as its arrow does (place; the maintainer, 2026-12-08). At a lesser
            zoom it is HEAD_SEEN points long, so that it can be seen. With Equal scale unticked an axis
            can be zoomed by itself, and the factor is the mean of the two axes' factors (the
            square root of their product): a head keeps its shape. A change of the room the
            plot has in the window (a resize, the subplot's settings, a move to a screen with
            another number of dots per inch) is not a zoom: the factor stays as it was."""
            m = self.axes.transData.get_affine().get_matrix()
            scale = np.sqrt(abs(m[0, 0] * m[1, 1] - m[0, 1] * m[1, 0]))  # pixels per unit of the plot, the mean of the two axes'
            # The room the plot has in the window, in pixels: a resize changes it, and so does a
            # move to a screen with another number of dots per inch, never a zoom. (Under a run's
            # fixed view a zoom can change the size of the plot's frame within that room.)
            size = tuple(self.axes.get_position(original=True).transformed(self.axes.figure.transFigure).size)
            zoom = self.zoom
            if not scale > 0:  # a plot with no size: nothing to measure
                return zoom["factor"]
            if zoom["scale"] is None:  # the first draw at the view the window set
                zoom.update(scale=scale, size=size)
            elif size != zoom["size"]:  # a resize: the scale it changed is not counted
                zoom.update(scale=scale / zoom["factor"], size=size)
            zoom["factor"] = scale / zoom["scale"]
            return zoom["factor"]

        def place(self, points, zoom):
            """Each arrow's transform for this draw; points is the number of pixels in a point,
            zoom the factor zoomed gives.

            A head is a third of its arrow's length on the screen (HEAD_SHARE), so that it
            never hides how long its arrow is, and HEAD_LENGTH points at the most, so that
            the head of a long arrow is no bigger than an arrowhead usually is, however far
            the plot is zoomed in. No head is shorter than HEAD_SEEN points, at any zoom: the
            head of an arrow too short to see, a Mario who moves slowly or not at all, is
            all that is drawn of him, and it has to be large enough to show where he is and
            which way he faces. (The maintainer, 2026-12-15. Until then the shortest head was
            HEAD_LEAST points times the zoom, 1 point at the view the window sets: less than
            a pixel of ink. A quarter of the store's squish cancels have a forward speed
            under 1, and they could not be seen.) Zoomed in over 3 times the shortest head is
            HEAD_LEAST points times the zoom, as it has been since 2026-12-08, so it grows as
            the plot is zoomed in, as an arrow does. (The maintainer,
            2026-12-08. For a few hours that day the heads were 6 points times the zoom, and
            hid the arrows' lengths at the view the window sets, more so zoomed in.) At an
            arrow length of 0 there is no arrow to measure a head against, and every head is
            HEAD_LENGTH points long. The shafts always have their arrows' lengths: at 0 they
            are hidden, and not placed. A shaft runs from its head's base back to where its
            arrow begins. For a negative speed the arrow begins ahead of Mario, and its shaft
            runs from the head's tip forward to there, the whole length of the arrow."""
            tips, direction, length, backward = self.arrows
            to_screen = self.axes.transData
            at = to_screen.transform(tips)
            along = direction @ to_screen.get_affine().get_matrix()[:2, :2].T  # one unit along each arrow, in pixels (the plot's axes are linear)
            unit = np.hypot(along[:, 0], along[:, 1])
            cos, sin = along[:, 0] / unit, along[:, 1] / unit  # the way each arrow points on the screen
            most = HEAD_LENGTH * points
            if length is None:  # the heads at an arrow length of 0
                head = np.full(len(tips), most)
            else:
                reach = length * unit  # each arrow's length on the screen, in pixels
                least = max(HEAD_SEEN, HEAD_LEAST * zoom) * points  # never too small to see
                head = np.minimum(np.maximum(reach * HEAD_SHARE, least), most)  # from the tip to the head's base
            t = self._transforms
            if self.head:
                size = head / HEAD_LENGTH  # pixels per point of the head's shape
                t[:, 0, 0] = t[:, 1, 1] = cos * size
                t[:, 1, 0] = sin * size
                t[:, 0, 1] = -sin * size
                t[:, 0, 2], t[:, 1, 2] = at[:, 0], at[:, 1]
            else:
                # Pixels behind the tip, along the arrow's direction: where the shaft leaves
                # the head, and where the arrow begins. An arrow shorter than its head has no
                # shaft behind it; a negative speed's shaft leaves from the tip, forward.
                leaves = np.where(backward, 0.0, head)
                begins = np.where(backward, -reach, np.maximum(reach, head))
                t[:, 0, 0] = (leaves - begins) * cos
                t[:, 1, 0] = (leaves - begins) * sin
                t[:, 0, 2] = at[:, 0] - leaves * cos
                t[:, 1, 2] = at[:, 1] - leaves * sin

        def fill_as_one(self, renderer):
            """All the heads as one shape, filled in one pass, for a single colour. matplotlib
            draws a collection's shapes one at a time unless they are all the same; the old
            dots were, the heads are turned each its own way. 200,000 heads take 0.3 s this
            way and 0.5 s one at a time on matplotlib 3.11.2, the database viewer's; on 3.9.4
            both take 0.3 s. In an opaque colour, as the database viewer's, the picture is
            the same but for a few pixels at the edges where two heads overlap."""
            t = self._transforms
            corners = self._paths[0].vertices[:3]  # the tip and the two corners of the shape
            points = np.einsum("nij,kj->nki", t[:, :2, :2], corners) + t[:, None, :2, 2]
            vertices = np.concatenate([points, points[:, :1]], axis=1).reshape(-1, 2)
            codes = np.tile(np.array([Path.MOVETO, Path.LINETO, Path.LINETO, Path.CLOSEPOLY], dtype=Path.code_type), len(t))
            gc = renderer.new_gc()
            self._set_gc_clip(gc)
            gc.set_linewidth(0)
            gc.set_snap(False)
            renderer.draw_path(gc, Path(vertices, codes), IdentityTransform(), tuple(self.get_facecolor()[0]))
            gc.restore()

    return ArrowPart


class Arrows:
    """The plot's arrows: each along a direction, from behind Mario's position to his
    position, where it ends in an arrowhead whose tip is exactly on the position (the
    maintainer, 2026-12-08; until then a dot was there, which showed no direction, and the R
    script's arrows, and these until earlier that day, went on one unit past him, with the
    dot there). A head is a triangle a third as long as its arrow on the screen, so that it
    never hides the arrow's length: 6 points long and 4.5 wide at the most, however far the
    plot is zoomed in, and 3 points long at the least, so that a Mario who moves slowly or
    not at all can be seen (the maintainer, 2026-12-15; until then 1 point at the view the
    window sets), or 1 point times the zoom where that is more (the maintainer, 2026-12-08; ArrowPart.place). How far behind his position an arrow begins is the arrow length times the
    speed (ArrowLength, the maintainer, 2026-12-08): half the speed at the 0.5 every window
    starts with, where the R script's arrows began; the whole speed at 1, so that the arrow
    is as long as the speed (under Velocity, the distance he moves in a frame); at 0 no
    shaft is drawn, only the heads. A negative speed, as a forward speed backward is, begins
    the arrow ahead of him. Its head still points along the direction, the way he faces, and
    its shaft comes out of the head's tip, forward (the maintainer, 2026-12-12). Until then
    the head pointed back to him, and a negative speed looked like a positive one the other
    way.

    The plot shows the level from above (the maintainer, 2026-12-09): the game's x across
    it, -x on the left and +x on the right, and the game's z down it, -z at the top and +z
    at the bottom. Until then z ran across and x up. The callers give the game's x and z,
    whatever their own order of the columns. A direction is a game angle: 0 points toward
    +z, down the plot, and 16384 toward +x, to the right. To show z growing downward, the
    plot's y axis is turned upside down when the arrows are made. Every view the viewers
    set passes the larger z as the plot's bottom (fit, and the viewer's fixed view): passed
    the smaller z as the bottom, matplotlib would turn the axis right side up again.
    matplotlib leaves the axis upside down when it moves the view itself: under the equal
    scale, at a zoom box or a pan, and when it fits the view to a plot's first arrows by
    itself.

    Which direction and speed is the caller's: both
    viewers give Mario's facing and forward speed, or his velocity over the ground, as the
    window's Arrows buttons choose (ArrowSource), and under Velocity his facing for the
    direction of a state with no velocity (the maintainer, 2026-12-08). The viewer draws one for each bin of a
    run's states, the database viewer one for each row of a result, and finds the one a
    click picked with nearest."""

    def __init__(self, axes, picker=None):
        self.axes = axes
        self.picker = picker  # None: a click picks no arrow; True: it picks those whose shaft or head is within 5 pixels of it (matplotlib's default for a collection)
        self.shafts = None
        self.heads = None
        self.segments = None  # the last arrows drawn, for fit and for the one a click picked; at a length of 0, from the tip to the tip
        # The plot's scale in pixels per unit at the view the window set (None until a draw at
        # it), and the room the plot had in the window and the zoom factor at the last draw
        # (ArrowPart.zoomed).
        self.zoom = {"scale": None, "size": None, "factor": 1.0}
        axes.yaxis.set_inverted(True)  # z down the plot, from the start: a first draw with Autoscale unticked fits the view to the arrows the way round the axis is

    def draw(self, x, y, angle, speed, colors, autoscale, length=ARROW_LENGTH):
        """The arrows of these arrays, in place of the last: each with its colour, one for
        all or one each, from length times its speed behind its position to the position;
        with autoscale, the axes fitted to them. x is the game's x and y its z, the plot's
        across and down."""
        import numpy as np
        radians = angle * ANGLE_TO_RADIANS
        s, c = np.sin(radians), np.cos(radians)  # a game angle's step along x and along z, as the game moves Mario (sins, coss)
        if length > 0:
            x0, y0 = x - speed * s * length, y - speed * c * length  # times 0.5 is exact: at 0.5 an arrow begins where it began before the box, bit for bit
        else:
            x0, y0 = x, y  # no shaft: an arrow is its head, for fit and nearest
        segments = np.stack([np.stack([x0, y0], axis=1), np.stack([x, y], axis=1)], axis=1)
        tips = segments[:, 1]
        direction = np.stack([s, c], axis=1)  # the head's, whatever the speed's sign
        backward = speed < 0  # the arrow begins ahead of Mario, and its shaft comes out of the head's tip
        first = self.shafts is None
        if first:
            ArrowPart = arrow_part_type()
            self.shafts = self.axes.add_collection(ArrowPart(False, self.picker, self.zoom), autolim=False)
            self.heads = self.axes.add_collection(ArrowPart(True, self.picker, self.zoom), autolim=False)
        # The parts are placed in pixels, so matplotlib does not take the arrows into the
        # plot's data limits by itself, as it did for the shafts and dots before the heads.
        # Every draw sets them to its arrows here. The equal scale reads them to choose the
        # axis it widens: limits left from a plot's first arrows, set only then until
        # 2026-12-09, made it narrow the view of a later, larger result instead, and cut off
        # its arrows. A window whose first arrows come with Autoscale unticked is fitted to
        # them at the next draw, as it was then. That draw is the parts' first, so the zoom
        # is counted from that view.
        self.axes.ignore_existing_data_limits = True
        self.axes.update_datalim(segments.reshape(-1, 2))
        if first:
            self.axes.autoscale(None)
        lengths = np.abs(speed) * length  # each arrow's length, in the plot's units
        self.shafts.set_arrows(tips, direction, lengths, backward, colors)
        self.heads.set_arrows(tips, direction, lengths if length > 0 else None, backward, colors)  # None: no arrow to measure a head against
        self.shafts.set_visible(length > 0)  # hidden, the shafts take no time to draw, and a click cannot pick them
        self.heads.set_visible(True)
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
        self.axes.set_ylim(bottom=hi[1] + pad_y, top=lo[1] - pad_y)  # z down the plot: the larger z at the bottom
        self.view_set()

    def view_set(self):
        """The window has set the plot's view: fitted it to the arrows, or set a run's fixed
        view. At the plot's next draw the zoom is 1 again: the shortest head is HEAD_SEEN
        points long, and it grows with the plot once the plot is zoomed in over 3 times
        (ArrowPart.zoomed)."""
        self.zoom["scale"] = None

    def clear(self):
        """No arrows: what was drawn goes (a filter, a rewritten CSV, an empty result)."""
        if self.shafts is not None:
            self.shafts.set_visible(False)
            self.heads.set_visible(False)
        self.segments = None

    def nearest(self, mouse):
        """The arrow a click picked, mouse being the click's mouse event: of the arrows the
        click counts for, by their shaft or their head, the one nearest the click on screen;
        None when it counts for none. matplotlib counts a click for a shaft only beside it,
        not past its ends, so a short shaft is hard to hit, and at a length of 0 no shaft is
        drawn: then a click counts only for the heads. Nearest is measured to the arrow as
        the screen shows it: the line from where it begins to its tip, or from its head's
        base for an arrow shorter than its head. The line goes on through the head, where
        the shaft stops at the head's base, so a click inside a head is measured to the
        head's middle, not to the end of its shaft. For a negative speed the line runs from
        where the arrow begins, ahead of the head, through the tip to the head's base."""
        import numpy as np
        if self.segments is None:
            return None
        reached = [artist.contains(mouse)[1].get("ind", []) for artist in (self.shafts, self.heads)]
        indices = np.union1d(reached[0], reached[1]).astype(int)
        if not len(indices):
            return None
        heads = self.heads.get_transforms()[indices, :2]  # as the last draw placed them, which is what the click was on
        b = heads[:, :, 2]  # the tip
        a = heads @ np.array([-HEAD_LENGTH, 0.0, 1.0])  # the head's base
        if self.shafts.get_visible():
            backward = self.shafts.arrows[3][indices]
            b = np.where(backward[:, None], a, b)  # a negative speed's line ends at the head's base, past the tip
            a = self.shafts.get_transforms()[indices, :2] @ np.array([1.0, 0.0, 1.0])  # where the arrow begins; the base for an arrow shorter than its head
        ab = b - a
        point = np.array([mouse.x, mouse.y], dtype=float)
        along = np.clip(((point - a) * ab).sum(axis=1) / np.maximum((ab * ab).sum(axis=1), 1e-12), 0.0, 1.0)
        distance = ((a + along[:, None] * ab - point) ** 2).sum(axis=1)
        return int(indices[np.argmin(distance)])


class ArrowLength:
    """The Arrow length box in a window's bar: how far behind Mario's position an arrow
    begins, as a share of his speed (Arrows; the maintainer, 2026-12-08: at 1 an arrow is as
    long as the speed, at 0 only the heads are drawn, and at the start an arrow begins where
    it began before the box). It is ARROW_LENGTH at every start and is not saved, as
    the Autoscale and Equal scale boxes are not. Its up and down buttons step it by 0.1 from 0
    to 1, and a number typed in is applied with Enter: any number of 0 or more. A change is
    passed to on_change(length) once the box has not changed for SETTLE_MS, so that a button
    held down redraws the plot once, not at every step: a redraw of 200,000 arrows takes
    about a second. A typed entry that is not such a number is refused: say(text) gives the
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


class ArrowSource:
    """The Arrows buttons in a window's bar: what the arrows show (the maintainer,
    2026-12-08). Facing, the choice at every start: Mario's facing, and his forward speed
    along it. Velocity: his velocity over the ground, where he goes and how fast. On the
    ground the two are nearly the same; in the air a stick held across his facing moves him
    sideways, which only the velocity shows. Like the Arrow length box, the choice is not
    saved. A change is passed to on_change(velocity), True for Velocity; a click on the
    choice in force passes nothing. enable(False) greys the buttons, while a window cannot
    act on a change."""

    def __init__(self, parent, on_change):
        import tkinter as tk
        self.on_change = on_change
        self.velocity = False  # the choice the arrows are drawn by
        self.choice = tk.StringVar(value="facing")
        self.frame = tk.Frame(parent)  # the caller packs it
        tk.Label(self.frame, text="Arrows").pack(side=tk.LEFT, padx=(0, 2))
        self.buttons = [tk.Radiobutton(self.frame, text=text, value=value, variable=self.choice, command=self.changed)
                        for text, value in (("Facing", "facing"), ("Velocity", "velocity"))]
        for button in self.buttons:
            button.pack(side=tk.LEFT)

    def changed(self):
        velocity = self.choice.get() == "velocity"
        if velocity != self.velocity:
            self.velocity = velocity
            self.on_change(velocity)

    def enable(self, enabled):
        for button in self.buttons:
            button.config(state="normal" if enabled else "disabled")


# ---------------------------------------------------------------------------- the filter panel

class FilterPanel:
    """The filters beside a plot, in the manner of a shop's facets: a section per column, the
    columns in groups that open and close with a click on their header (the maintainer,
    2026-12-08). The viewer names its groups, each with its columns in their order: groups is
    a list of (title, [column, ...]). A column no group names goes into OTHER_GROUP, last, in
    the data's order; a group with none of the data's columns is not shown. Every group starts
    closed but those the viewer names in `opened`, and its header counts its columns and the
    ones filtered. A categorical column has a checkbox per value with the number of rows
    holding it that the filter on every other column passes (checked values pass; none
    checked passes every row); every other has a min and a max box, under the least and
    greatest value among the rows the whole filter passes, the column's own bounds included
    (the maintainer, 2026-12-07). A column the data names in `searched` has a box instead: a
    row passes when its text contains what is typed there (the database viewer's titles and
    run names, the maintainer, 2026-12-12). A column the data names in `parameters` is not a
    filter but a value that the filters of other columns use, such as the frame they are
    worked out on (the database viewer's pyramid on a frame, the maintainer, 2026-12-13): it
    has one box, with a hint under it when the data gives one, and the box goes back to the
    value in force when what is typed there is refused. Enter in any box applies every box as
    typed, whether it was applied before or not (the maintainer, 2026-12-13), so that a frame,
    a point and the filters that use them go in together (_apply_all). A checkbox applies
    itself when it is clicked. The columns of a tuple in `paired` share a row, side by side,
    each with its name over its box; they are in one group. The filters in force are listed
    at the top, each with a button that drops it; a parameter is not among them, and a
    group's header does not count it as filtered. A column's name heads its section, on more
    than one line when it is wider than the panel. Every change hands the whole filter to
    on_change, and a parameter's text to on_parameter(name, text), each of which returns the
    message when it is refused; the panel shows that and bad entries itself. A viewer that
    gives on_apply gets an Apply button beside Clear all, which calls it, and turns the button
    on and off with offer_apply: the database viewer's puts the panel's query back in its
    query box (the maintainer, 2026-12-14). group_of holds
    the group of each column the viewer named. A viewer whose columns come later, as the
    database viewer's settings of the runs' configs do, adds them to it before the refresh
    that shows them.

    The data it shows has:
    - filter: the filter in force, column -> {"min", "max", "values", "contains"} with the
      keys in force; "values" are the texts of the checked boxes, "contains" the text typed
      in a column's box;
    - facets(): per column, in order, (name, value text -> rows holding it, or None for a
      range, the least value, the greatest), the counts over the rows the filter on every
      other column passes and the range over the rows the whole filter passes;
    - facet_order(name): the sort key of a categorical column's value texts;
    - format(name, value): a value as the column shows it;
    - parse_bound(name, text): a bound typed into a box as a value, None when it is not one;
    - describe(name, part): one column's filter as the list at the top shows it;
    - overflowed: the categorical columns shown as ranges, past FACET_VALUES_CAP values;
    - searched, if it has it: the columns with a box for text they contain, whose facets give
      no counts;
    - parameters, if it has them: name -> its value, None for none, for the columns that are
      values the filters of other columns use; their facets give no counts, and
      parameter_hint(name) gives the line under the box, or None for none."""

    WIDTH = 300
    OTHER_GROUP = "Other columns"
    HEAD_COLOUR = "gray88"  # a group's header, so that it stands apart from the columns in it

    def __init__(self, parent, data, on_change, groups=(), on_parameter=None, opened=(), paired=(), on_apply=None):
        import tkinter as tk
        from tkinter import ttk
        self.tk = tk
        self.data = data
        self.on_change = on_change
        self.on_parameter = on_parameter
        self.group_titles = [title for title, _ in groups] + [self.OTHER_GROUP]
        self.group_of = {column: title for title, columns in groups for column in columns}
        self.rank = {column: i for _, columns in groups for i, column in enumerate(columns)}  # a column's place in its group
        self.groups = {}  # title -> its widgets, its columns, and whether it is open; made with its first column
        self.opened = set(opened)  # the titles of the groups open at the start
        self.pair_of = {column: pair for pair in paired for column in pair}  # a column -> the columns that share its row
        self.pair_rows = {}  # such columns -> the row they share, made with the first of them
        self.frame = tk.Frame(parent, width=self.WIDTH)
        self.head = tk.Frame(self.frame)
        self.head.pack(fill=tk.X, padx=6, pady=(6, 0))
        tk.Label(self.head, text="Filters", font=("TkDefaultFont", 10, "bold")).pack(side=tk.LEFT)
        self.clear_all = tk.Button(self.head, text="Clear all", state=tk.DISABLED, command=lambda: self.change({}))
        self.clear_all.pack(side=tk.RIGHT)
        self.apply = None  # Apply, left of Clear all, when the viewer gives on_apply; offer_apply turns it on and off
        if on_apply is not None:
            self.apply = tk.Button(self.head, text="Apply", state=tk.DISABLED, command=on_apply)
            self.apply.pack(side=tk.RIGHT, padx=(0, 6))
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

    def offer_apply(self, on):
        """Apply on or off, when the panel has it."""
        if self.apply is not None:
            self.apply.config(state=self.tk.NORMAL if on else self.tk.DISABLED)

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
        added = False
        searched = getattr(data, "searched", ())
        parameters = getattr(data, "parameters", {})
        for name, counts, lo, hi in facets:
            kind = ("value" if name in parameters else "values" if counts is not None else "contains" if name in searched
                    else "range")
            section = self.sections.get(name)
            if section is None:
                section = self.sections[name] = self._section(name)
                added = True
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
            elif kind == "contains":
                text = part.get("contains")
                if text != section["shown"]:
                    section["contains"].set(text or "")
                    section["shown"] = text
            elif kind == "value":
                value = parameters[name]
                if value != section["shown"]:
                    section["value"].set("" if value is None else format_number(value))
                    section["shown"] = value
                hint = data.parameter_hint(name)
                section["hint"].config(text=hint or "")
                if hint:
                    section["hint"].pack(fill=self.tk.X)
                else:
                    section["hint"].pack_forget()  # no empty line under the box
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
        if added:
            self._place()
        if added or data.filter != self.shown_filter:
            self._list_active()

    def _section(self, name):
        """A column's section, in its group, and in the row it shares when `paired` names it;
        _place packs it."""
        tk = self.tk
        group = self._group(self.group_of.get(name, self.OTHER_GROUP))
        group["columns"].append(name)
        parent = group["body"]
        pair = self.pair_of.get(name)
        if pair is not None:
            if pair not in self.pair_rows:
                self.pair_rows[pair] = tk.Frame(group["body"])
            parent = self.pair_rows[pair]
        frame = tk.Frame(parent)
        tk.Label(frame, text=name, font=("TkDefaultFont", 9, "bold"), anchor="w", justify=tk.LEFT,
                 wraplength=self.WIDTH - 30).pack(fill=tk.X)  # a long name, such as a stage's config setting, on two lines
        body = tk.Frame(frame)
        body.pack(fill=tk.X)
        return {"kind": None, "frame": frame, "body": body, "rows": {}, "min": None, "max": None, "value": None, "shown": None,
                "hint": None}

    def _group(self, title):
        """The group's widgets, made the first time a column of it comes: a header that opens and
        closes it on a click, and the frame its columns go in, packed only while it is open. It
        starts open when `opened` names it."""
        group = self.groups.get(title)
        if group is not None:
            return group
        tk = self.tk
        frame = tk.Frame(self.inner)
        head = tk.Frame(frame, bg=self.HEAD_COLOUR, cursor="hand2")
        head.pack(fill=tk.X)
        label = tk.Label(head, text="", bg=self.HEAD_COLOUR, font=("TkDefaultFont", 9, "bold"), anchor="w")
        label.pack(side=tk.LEFT, padx=(4, 0), pady=2)
        note = tk.Label(head, text="", bg=self.HEAD_COLOUR, fg="royalblue")  # how many of its columns are filtered
        note.pack(side=tk.RIGHT, padx=(0, 4))
        for widget in (head, label, note):
            widget.bind("<Button-1>", lambda event, t=title: self._toggle(t))
        group = self.groups[title] = {"frame": frame, "label": label, "note": note, "body": tk.Frame(frame), "columns": [],
                                      "open": title in self.opened}
        if group["open"]:
            group["body"].pack(fill=tk.X)
        return group

    def _toggle(self, title):
        group = self.groups[title]
        group["open"] = not group["open"]
        if group["open"]:
            group["body"].pack(fill=self.tk.X)
        else:
            group["body"].pack_forget()
        self._head(title)

    def _head(self, title):
        group = self.groups[title]
        sign = "▾" if group["open"] else "▸"  # pointing down while open, right while closed
        group["label"].config(text=f"{sign}  {title}   ({len(group['columns'])})")
        filtered = sum(1 for name in group["columns"] if name in self.data.filter)
        group["note"].config(text=f"{filtered} filtered" if filtered else "")

    def _place(self):
        """Pack the groups in their order, and in each its columns in the order the viewer names
        them, the data's for the columns no group names. Columns that share a row go in it side
        by side, and the row goes where the first of them comes."""
        data_order = {name: i for i, name in enumerate(self.sections)}
        for title in self.group_titles:
            group = self.groups.get(title)
            if group is None:
                continue
            group["frame"].pack_forget()
            group["frame"].pack(fill=self.tk.X, padx=6, pady=(6, 0))
            group["columns"].sort(key=lambda name: (self.rank.get(name, len(self.rank)), data_order[name]))
            rows = set()  # the shared rows packed so far
            for name in group["columns"]:
                frame = self.sections[name]["frame"]
                frame.pack_forget()
                pair = self.pair_of.get(name)
                if pair is None:
                    frame.pack(fill=self.tk.X, padx=(10, 0), pady=(6, 0))
                    continue
                if pair not in rows:
                    rows.add(pair)
                    self.pair_rows[pair].pack_forget()
                    self.pair_rows[pair].pack(fill=self.tk.X, padx=(10, 0), pady=(6, 0))
                frame.pack(side=self.tk.LEFT, anchor="n", padx=(0, 12))

    def _build(self, section, name, kind, counts, order=None):
        """The section's controls for its kind: a checkbox per value, the min and max boxes, the
        box for text the column contains, or a parameter's box."""
        tk = self.tk
        for child in section["body"].winfo_children():
            child.destroy()
        section.update(kind=kind, rows={}, min=None, max=None, contains=None, value=None, shown=None, hint=None)
        if kind == "value":
            section["value"] = tk.StringVar()
            entry = tk.Entry(section["body"], textvariable=section["value"], width=11)
            entry.pack(anchor="w")
            entry.bind("<Return>", lambda event: self._apply_all())
            section["hint"] = tk.Label(section["body"], text="", fg="gray", anchor="w", justify=tk.LEFT, wraplength=self.WIDTH - 30)
            section["hint"].pack(fill=tk.X)
            return
        if kind == "contains":
            row = tk.Frame(section["body"])
            row.pack(fill=tk.X)
            section["contains"] = tk.StringVar()
            tk.Label(row, text="contains").pack(side=tk.LEFT, padx=(0, 2))
            entry = tk.Entry(row, textvariable=section["contains"])
            entry.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(0, 8))
            entry.bind("<Return>", lambda event: self._apply_all())
            tk.Label(section["body"], text="case ignored; empty for every row", fg="gray", anchor="w").pack(fill=tk.X)
            return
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
            entry.bind("<Return>", lambda event: self._apply_all())
        section["hint"] = tk.Label(section["body"], text="", fg="gray", anchor="w")
        section["hint"].pack(fill=tk.X)

    def _values_changed(self, name):
        chosen = {text for text, (var, _) in self.sections[name]["rows"].items() if var.get()}  # the values as written
        self._update(name, values=chosen or None)

    def _apply_all(self):
        """Enter in any box: every box applied as typed, whether it was applied before or not
        (the maintainer, 2026-12-13), so that a frame, a point and the filters that use them go
        in with one Enter. A parameter given a value goes first, since a filter may need it;
        then the filter of every range and text box, with the checkboxes' values as they are;
        then a parameter emptied, which a filter in force may need. What is refused is said,
        each refusal in the message, and the rest still goes in: a parameter refused keeps its
        value, a bound that is not a number keeps the one in force, and a filter the data
        refuses (a min above its max) leaves the filter as it was. A parameter's box then shows
        the value in force: the one typed, or the one before when that is refused, since a
        value the box showed and the filters did not use would mislead. With nothing typed
        since the last change, nothing happens."""
        parameters = getattr(self.data, "parameters", {})
        typed = {name: section["value"].get().strip() for name, section in self.sections.items() if section["kind"] == "value"}
        typed = {name: text for name, text in typed.items() if text != ("" if parameters[name] is None else format_number(parameters[name]))}
        spec, messages = self._typed_filter()
        if not typed and not messages and spec == self.data.filter:
            return

        def said(message):
            if message and message not in messages:
                messages.append(message)
        for name, text in typed.items():
            if text:
                said(self.on_parameter(name, text))
        if spec != self.data.filter:
            said(self.on_change(spec))
        for name, text in typed.items():
            if not text:
                said(self.on_parameter(name, text))
        for name in typed:
            value = parameters[name]
            self.sections[name]["value"].set("" if value is None else format_number(value))
            self.sections[name]["shown"] = value
        self.say("\n".join(messages))
        self.refresh()

    def _typed_filter(self):
        """The filter the boxes hold, and the messages for the bounds that are not numbers: the
        range and text boxes as typed, a bound that is not a number as it is in force, and the
        checkboxes' values as they are in force."""
        spec = {name: dict(part) for name, part in self.data.filter.items()}
        messages = []
        for name, section in self.sections.items():
            typed = {}
            if section["kind"] == "range":
                for key in ("min", "max"):
                    text = section[key].get().strip()
                    bound = self.data.parse_bound(name, text) if text else None
                    if text and bound is None:
                        messages.append(f"{name}: '{text}' is not a number")
                    else:
                        typed[key] = bound
            elif section["kind"] == "contains":
                text = section["contains"].get()
                typed["contains"] = text if text.strip() else None
            part = spec.setdefault(name, {})
            for key, value in typed.items():
                if value is None:
                    part.pop(key, None)
                else:
                    part[key] = value
        return {name: part for name, part in spec.items() if part}, messages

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
            tk.Button(row, text="✕", padx=4, pady=0,
                      command=lambda n=name: self._update(n, min=None, max=None, values=None, contains=None)).pack(side=tk.LEFT)
            tk.Label(row, text=self.data.describe(name, part), anchor="w", justify=tk.LEFT,
                     wraplength=self.WIDTH - 40).pack(side=tk.LEFT, padx=(4, 0))
        if spec:
            self.active.pack(fill=tk.X, padx=6, after=self.head)
        else:
            self.active.pack_forget()  # an emptied frame would keep its last height
        self.clear_all.config(state=tk.NORMAL if spec else tk.DISABLED)
        for title in self.groups:
            self._head(title)  # its count of filtered columns
        self.shown_filter = {name: dict(part) for name, part in spec.items()}
