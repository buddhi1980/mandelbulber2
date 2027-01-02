#!/usr/bin/env python3
"""Fractal flythrough animation generator for Mandelbulber 2.

Plans a collision-free camera path through the void system of a fractal scene
using the distance field sampled with `mandelbulber2 -n --distance-points`,
converts it to keyframes, and validates the result with `--export-camera-path`
plus `--distance-points` in a repair loop. The generated .fract keeps the
original scene parameters and adds a [keyframes] section animating camera,
target and camera_top (airplane-style banking into turns, morphAkima).

Stages:
  1. sample a clearance grid over the scene (`-D` query points)
  2. A* through the voids (26-connected with a midpoint sag gate; optional
     bias toward thin passages and toward staying inside a radius); with
     --waypoints the route is chained: start -> wp1 -> ... -> wpN -> end,
     and the keyframes are pinned to the exact waypoint coordinates
  3. polyline repair against the continuous DE + local A* reroute of chokes
  4. curvature-adaptive keyframe placement + target/up-vector tracks
  5. write a candidate .fract, export its REAL interpolated frames, verify and
     repair at three granularities until clean: insert keys at violations
     (segment-timing split, only the affected frame windows re-exported/re-probed),
     re-plan persistent runs with local fine-grid A* + extra keys, then nudge
     individual anchors up the DE gradient (always uses the program as the oracle,
     so no spline reimplementation is needed)
  6. report; optionally render test frames

The collision criterion is absolute: with `-O DE_thresh=<v>` the "inside"
column of the points export means literally "distance to the surface <= v",
independent of image resolution (src/distance_points_export.cpp).

Example (mandelbox, extreme slit threading):
  fractal_flythrough.py --scene mandelbox.fract --out mandelbox_fly.fract \
      --start 3,-3,3 --end -3,3,-3 --keys 120 --de-thresh 1e-5 \
      --clearance 1.6e-3 --inside-radius 1.5 \
      --waypoints "1.7,0.98,1.43; 1.44,-0.2,1.31; -0.99,-1.6,-1.73"

Requires: mandelbulber2 >= 2.36 CLI (-D, --export-camera-path) and numpy.
"""

import argparse
import atexit
import heapq
import json
import os
import subprocess
import sys
import textwrap
import time

import numpy as np

DEP_COL, INSIDE_COL = 4, 7  # result CSV: x;y;z;frame;distance;iters;object_id;inside
UP = np.array([0.0, 0.0, 1.0])
# 0 = stage summaries (default), 1 = + subprocess timings and per-decision lines,
# 2 = + every probe candidate; set from --verbose in main()
VERBOSITY = 0


def log(msg):
    print(msg, flush=True)


def vlog(level, msg):
    """log only at the requested verbosity level (see VERBOSITY)"""
    if VERBOSITY >= level:
        log(msg)


def build_parser():
    p = argparse.ArgumentParser(
        description="Generate a collision-free keyframe flythrough for a Mandelbulber scene. "
                    "All options may also be supplied through a file with --config.",
        formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    p.add_argument("--config", default=None,
                   help="file with 'key = value' parameter lines (see --make-template); "
                        "command line arguments override the file")
    p.add_argument("--make-template", nargs="?", const="-", metavar="FILE",
                   help="write a commented parameter template to FILE ('-' for stdout) and exit")
    p.add_argument("--scene", required=True, help="input .fract scene")
    p.add_argument("--out", required=True, help="output .fract with the animation")
    p.add_argument("--start", required=True, help="start camera position x,y,z")
    p.add_argument("--end", required=True, help="end camera position x,y,z")
    p.add_argument("--waypoints", default=None,
                   help="intermediate points the camera must fly through, in order: "
                        "semicolon-separated x,y,z triples, e.g. '1,0,2; 0.5,-1,1.5'. "
                        "The route is chained start -> wp1 -> ... -> end and each free "
                        "waypoint becomes a pinned keyframe")
    p.add_argument("--wp-nudge", type=float, default=0.0,
                   help="last resort only: when a violation run sitting right at a pinned "
                        "waypoint cannot be cleared by moving its neighbour keys, allow "
                        "nudging the waypoint itself by up to this distance "
                        "(0 = waypoints are never moved; the report shows the residual)")
    p.add_argument("--nudge-radius", type=float, default=None,
                   help="base offset of the anchor-nudge probe star (the ladder tries it "
                        "at 1x/3x/9x); default 2 x clearance but no less than 0.002 - "
                        "lower it on dense-detail scenes where a full ladder step is "
                        "itself a big geometric jump")
    p.add_argument("--keys", type=int, default=100, help="approximate keyframe count")
    p.add_argument("--fpk", type=int, default=100, help="frames per keyframe")
    p.add_argument("--de-thresh", type=float, default=1e-3,
                   help="absolute threshold: 'inside' means DE <= this; the physical "
                        "'never inside the material' criterion of the whole pipeline")
    p.add_argument("--clearance", type=float, default=None,
                   help="target minimum DE of the final path (default 40 x de-thresh)")
    p.add_argument("--frame-clearance", type=float, default=None,
                   help="visual collision margin: frames with DE below this count as "
                        "violations for the whole validation/repair stack even though "
                        "they are not inside the material (0 = only de-thresh penetration "
                        "counts). de_thresh alone lets the camera hug the surface at "
                        "microns, which on paper-thin fractal folds looks like a fly-through")
    p.add_argument("--grid", type=int, default=176, help="clearance grid resolution per axis")
    p.add_argument("--grid-bounds", default=None,
                   help="optional 'lo,hi' override; default +/-1.2 x max corner "
                        "of start/waypoints/end")
    p.add_argument("--inside-radius", type=float, default=None,
                   help="route prefers max(|coord|) <= R (default 0.75 x min corner radius)")
    p.add_argument("--prefer-thin", type=float, default=None,
                   help="cost saturates at this passage width; prefer narrow (0 = off)")
    p.add_argument("--lookahead", type=float, default=0.42,
                   help="target distance ahead on the route, in scene units. Longer = smoother "
                        "but sluggish view (rotation smeared over the chord); shorter = snappy "
                        "but amplifies path jitter (angular noise ~ jitter/lookahead). "
                        "Rule of thumb: 1-2x the typical turn radius of the route.")
    p.add_argument("--key-min-spacing", type=float, default=0.09,
                   help="densest keyframe spacing (turns); keep near 2-3x --clearance")
    p.add_argument("--key-max-spacing", type=float, default=0.34,
                   help="longest keyframe spacing on straight runs; shorter pins the Akima "
                        "spline tighter to the validated corridor (fewer corner cuts)")
    p.add_argument("--speed-min", type=float, default=0.35,
                   help="flight speed multiplier in the tightest passages")
    p.add_argument("--speed-max", type=float, default=1.8,
                   help="flight speed multiplier in the widest passages")
    p.add_argument("--speed-smooth", type=float, default=0.6,
                   help="arc length (scene units) over which the clearance driving the speed "
                        "profile is averaged; longer = gentler speed transitions")
    p.add_argument("--room-radius", type=float, default=0.0,
                   help="radius (scene units) of the free-room query that complements the "
                        "raw DE in the speed profile: the camera accelerates where ROOM is "
                        "available even when prefer-thin keeps the corridor hugging walls "
                        "(0 = auto: 5 grid cells or 10x clearance, whichever is larger)")
    p.add_argument("--fpk-min", type=int, default=15,
                   help="lower clamp for per-key frames/sub-frames (upper end of slow flight)")
    p.add_argument("--fpk-max", type=int, default=0,
                   help="upper clamp for per-key frames/sub-frames (0 = no clamp; small = "
                        "less time-resolution for speed control)")
    p.add_argument("--bank-strength", type=float, default=0.16,
                   help="bank radians per unit curvature (0 disables banking)")
    p.add_argument("--bank-max", type=float, default=30.0, help="max bank in degrees")
    p.add_argument("--mandelbulber2", default=os.environ.get("MANDELBULBER2", "mandelbulber2"),
                   help="path to the mandelbulber2 binary")
    p.add_argument("--workdir", default=None,
                   help="scratch dir; reuse it to keep the grid cache between runs")
    p.add_argument("--test-frames", default="", help="comma-separated frame numbers to render")
    p.add_argument("--render-res", default="128x128", help="test render resolution")
    p.add_argument("--force", action="store_true", help="ignore the clearance grid cache")
    p.add_argument("--verbose", type=int, default=0, choices=(0, 1, 2),
                   help="logging level: 0 = stage summaries, 1 = + subprocess timings, "
                        "route segments, choke boxes and accepted nudge moves, "
                        "2 = + every probe candidate and keyframe-insertion decision")
    return p


def make_template(p):
    """generate a commented config template from the option definitions themselves,
    so the template can never drift out of sync with --help"""
    lines = [
        "# fractal_flythrough.py parameter template",
        "# syntax: key = value, one per line; '#' starts a comment; keys are the long option",
        "# names without dashes ('-' and '_' are interchangeable). Values below are the built-in",
        "# defaults; options given on the command line override this file.",
        "",
    ]
    for act in p._actions:
        if not act.dest or act.dest in ("help", "config", "make_template"):
            continue
        key = act.dest.replace("_", "-")
        for chunk in textwrap.wrap(act.help or "", 82, initial_indent="# ",
                                   subsequent_indent="# "):
            lines.append(chunk)
        if isinstance(act, argparse._StoreTrueAction):
            lines.append("# force = false")
        elif act.default is None:
            lines.append(f"# {key} =")
        else:
            lines.append(f"{key} = {act.default}")
        lines.append("")
    return "\n".join(lines)


def config_to_argv(argv):
    """expand --config FILE into '--key value' tokens placed BEFORE the real argv;
    argparse lets later occurrences win, so the command line overrides the file"""
    cfg_files, out, i = [], [], 0
    while i < len(argv):
        if argv[i] == "--config":
            cfg_files.append(argv[i + 1])
            i += 2
        elif argv[i].startswith("--config="):
            cfg_files.append(argv[i].split("=", 1)[1])
            i += 1
        else:
            out.append(argv[i])
            i += 1
    if not cfg_files:
        return argv
    expanded = []
    for cf in cfg_files:
        with open(cf) as f:
            for raw in f:
                line = raw.split("#", 1)[0].strip()
                if not line or "=" not in line:
                    continue
                key, val = (s.strip() for s in line.split("=", 1))
                flag = "--" + key.replace("_", "-")
                if not val:
                    continue
                if flag == "--force":
                    if val.lower() in ("1", "true", "yes", "on"):
                        expanded.append(flag)
                    continue
                expanded.extend([flag, val])
    return expanded + out


def parse_args():
    p = build_parser()
    argv = config_to_argv(sys.argv[1:])
    if "--make-template" in argv:
        k = argv.index("--make-template")
        target = "-"
        if k + 1 < len(argv) and not argv[k + 1].startswith("--"):
            target = argv[k + 1]
            argv = argv[:k + 1] + argv[k + 2:]
        else:
            argv = argv[:k] + argv[k + 1:]
        txt = make_template(p)
        if target == "-":
            print(txt)
        else:
            with open(target, "w") as f:
                f.write(txt)
            log(f"template written to {target}")
        sys.exit(0)
    # without --config the required-scene check would fire even for template requests;
    # make_template exits above, so parse normally from here
    return p.parse_args(argv)


class Flythrough:
    """State of one flythrough generation run.

    All scene queries go through the mandelbulber2 binary (-D points export,
    --export-camera-path), so the geometry truth is always exactly what a real
    render would see; numpy is used only for the bookkeeping in between.
    """

    def __init__(self, args):
        self.a = args
        self.mb = args.mandelbulber2
        # de: the absolute "inside the material" threshold used for EVERY query
        # (passed to -D via -O DE_thresh=...); clear: the clearance the planned
        # path should keep, and margin: what the coarse grid A* is allowed to use
        # (deliberately larger than clear so repair has room to work with)
        self.de = args.de_thresh
        self.clear = args.clearance if args.clearance else max(40 * self.de, 2e-4)
        # the frame-level bad predicate used by every validation stage: penetration
        # (de_eval marks those -1) OR a visual hug below --frame-clearance
        self.fbad = max(self.de, args.frame_clearance or 0.0)
        self.wd = args.workdir or os.path.join(
            os.environ.get("TMPDIR", "/tmp"), f"flythrough_{os.getpid()}")
        os.makedirs(self.wd, exist_ok=True)
        self._lock_workdir()
        self.start = np.array([float(v) for v in args.start.split(",")])
        self.end = np.array([float(v) for v in args.end.split(",")])
        # intermediate points, in the order the camera must visit them; each one is
        # an x,y,z triple, the list entries are separated by ';' (commas are taken
        # by the coordinates), so a config-file value needs no extra quoting
        self.wps = []
        if args.waypoints:
            for chunk in args.waypoints.split(";"):
                chunk = chunk.strip()
                if not chunk:
                    continue
                v = [float(x) for x in chunk.split(",")]
                if len(v) != 3:
                    raise SystemExit(f"waypoints: '{chunk}' is not an x,y,z triple")
                self.wps.append(np.array(v))
        # the untouched request: nudged coordinates stay visible as a residual in the
        # report's waypoint_hit_deviation column
        self.wps_req = [w.copy() for w in self.wps]
        self.anchors = [self.start] + self.wps + [self.end]
        # "inside the outline" is defined by a cube of max(|coord|) <= inside_r;
        # default sits comfortably inside the corner formed by start/end, but must
        # still cover every waypoint, otherwise the A* cost fights the route
        # through the very points the user asked to visit
        corner = min(np.abs(self.start).max(), np.abs(self.end).max())
        if args.inside_radius is not None:
            self.inside_r = args.inside_radius
        else:
            self.inside_r = max([0.75 * corner] + [np.abs(w).max() for w in self.wps])
        # A* passage-width cost saturation (see node_w)
        self.thin_w = args.prefer_thin if args.prefer_thin is not None else 2.5 * self.clear
        # the A* acceptance margin must sit ABOVE the repair clearance, otherwise the
        # route dives into passages the probe repair can never pull out of
        self.margin = 2.5 * self.clear
        ext = max(np.abs(a).max() for a in self.anchors) * 1.2
        if args.grid_bounds:
            self.lo, self.hi = (float(v) for v in args.grid_bounds.split(","))
        else:
            self.lo, self.hi = -ext, ext
        self.N = args.grid
        self.step = (self.hi - self.lo) / (self.N - 1)
        self.DS = 0.0015  # dense corridor spacing (points per unit arc = 1/DS)
        self.use_global_bias = True
        # probe-star directions shared by both repair passes (fixed seed keeps the
        # whole pipeline deterministic)
        dirs = np.random.default_rng(7).normal(size=(24, 3))
        dirs = np.concatenate([dirs, -dirs, np.eye(3), -np.eye(3)])
        self.probe_dirs = dirs / np.linalg.norm(dirs, axis=1, keepdims=True)

    # ------------------------------------------------------------- plumbing
    def _lock_workdir(self):
        """One flythrough at a time per --workdir. All scratch files (candidate.fract,
        the val/rep/nudge CSVs, path*.chan) have fixed names, so two concurrent runs
        sharing a workdir overwrite each other's oracle inputs mid-flight. clearance.npy
        is the deliberate exception: it is read-only during a run, so seeding it into a
        fresh workdir transfers the cache and nothing else. Stale locks (dead pid) are
        replaced."""
        lock = os.path.join(self.wd, ".flythrough.lock")
        if os.path.exists(lock):
            try:
                pid = int(open(lock).read().strip())
                os.kill(pid, 0)
                raise SystemExit(f"workdir {self.wd} is in use by pid {pid}; "
                                 "wait for it or use a separate --workdir")
            except (ValueError, ProcessLookupError):
                log(f"lock: replacing stale lock in {self.wd}")
        with open(lock, "w") as f:
            f.write(str(os.getpid()))
        atexit.register(lambda: os.path.exists(lock) and os.remove(lock))

    def _env(self):
        return {"LC_ALL": "C", "HOME": os.environ.get("HOME", "/root"), "PATH": "/usr/bin:/bin"}

    def _call(self, cmd, why):
        """one mandelbulber2 run; level 1 logs the command and the wall time, since the
        grid sampling and full-path exports are the minutes-long parts of a run"""
        vlog(1, f"  exec: [{why}] {' '.join(os.path.basename(c) if i == 0 else c for i, c in enumerate(cmd))[:200]}")
        t0 = time.time()
        subprocess.run(cmd, capture_output=True, check=True, env=self._env())
        vlog(1, f"  exec: [{why}] done in {time.time() - t0:.1f}s")

    def de_eval(self, points, tag):
        """DE (distance to the fractal surface) at arbitrary world points.

        Runs the scene through 'mandelbulber2 -n -D' with our absolute DE_thresh
        override, so the returned -1 marks points that are inside the material at
        that threshold, while non-negative values are the raw DE estimates. The
        DE is a conservative lower bound of the true distance - using it directly
        as the clearance makes every decision biased AWAY from geometry.
        """
        fn = os.path.join(self.wd, f"{tag}.csv")
        out = os.path.join(self.wd, f"{tag}_r.csv")
        with open(fn, "w") as f:
            for p in points:
                f.write(f"{p[0]:.9f};{p[1]:.9f};{p[2]:.9f}\n")
        self._call([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                    "-O", f"DE_thresh={self.de}"], f"de_eval {tag} ({len(points)} pts)")
        res = []
        with open(out) as f:
            for line in f:
                if line.startswith("#") or line.startswith("x;"):
                    continue
                p = line.strip().split(";")
                res.append(float(p[DEP_COL]) if p[DEP_COL] and int(p[INSIDE_COL]) == 0 else -1.0)
        os.remove(fn)
        os.remove(out)
        return np.array(res)

    def vox(self, p):
        return tuple(min(max(int(round((v - self.lo) / self.step)), 0), self.N - 1) for v in p)

    # ------------------------------------------------------- stage 1: grid
    def build_grid(self):
        # N and the bounds are part of the identity: a plain clearance.npy reused
        # across runs with different --grid/--grid-bounds would silently feed a
        # wrongly indexed array to the A* (verified: --grid 9 on a 176^3 cache runs
        # "successfully" through the corner slice of the old volume)
        cache = os.path.join(self.wd, f"clearance_{self.N}_{self.lo:g}_{self.hi:g}.npy")
        if os.path.exists(cache) and not self.a.force:
            self.d = np.load(cache)
            log(f"grid: loaded cache ({self.N}^3)")
            return
        n = self.N
        fn = os.path.join(self.wd, "grid.csv")
        out = os.path.join(self.wd, "grid_r.csv")
        with open(fn, "w") as f:
            for i in range(n):
                x = self.lo + self.step * i
                for j in range(n):
                    y = self.lo + self.step * j
                    f.write("".join(f"{x:.5f};{y:.5f};{self.lo + self.step * k:.5f}\n"
                                    for k in range(n)))
        log(f"grid: sampling {n ** 3:,} points ...")
        self._call([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                    "-O", f"DE_thresh={self.de}"], "grid sampling")
        d = np.zeros((n, n, n), dtype=np.float32)
        i = 0
        with open(out) as f:
            for line in f:
                if line.startswith("#") or line.startswith("x;"):
                    continue
                p = line.strip().split(";")
                d.reshape(-1)[i] = float(p[DEP_COL]) if p[DEP_COL] and int(p[INSIDE_COL]) == 0 else 0.0
                i += 1
        np.save(cache, d)
        os.remove(fn)
        os.remove(out)
        self.d = d
        log(f"grid: free cells above {self.margin:.1e}: {(d > self.margin).mean():.3f}")

    # ------------------------------------------------------- stage 2: A*
    def node_w(self, t, c):
        """A* node cost multiplier.

        Thin preference: the cost GROWS with local clearance up to thin_w, so of
        two equally short corridors the one threading tighter geometry is cheaper
        (this is what turns "prefer small holes" into a shortest-path problem).
        Inside bias: leaving the max(|coord|) <= inside_r cube is expensive but
        allowed, so a sealed pinch can still be bypassed outside at a price."""
        w = 1.0
        if self.thin_w > 0:
            w *= 1.0 + 2.2 * min(c, self.thin_w) / self.thin_w
        m = max(abs(self.lo + self.step * t[0]),
                abs(self.lo + self.step * t[1]),
                abs(self.lo + self.step * t[2]))
        if m > self.inside_r:
            w *= 6.0 if m <= self.inside_r * 1.2 else 30.0
        return w

    def mid_clear(self, v, t):
        """Worst DE among the 8 cells around the midpoint of a diagonal edge.

        The graph only knows cell centres, but the camera travels the CHORD
        between them: a face/body diagonal can cut a corner its two endpoints
        claim is free. Diagonal edges use this as an extra acceptance test."""
        hm = [(v[i] + t[i]) / 2.0 for i in range(3)]
        i0, j0, k0 = (int(np.floor(x)) for x in hm)
        best = 1e9
        for di in (0, 1):
            for dj in (0, 1):
                for dk in (0, 1):
                    a, b, c2 = i0 + di, j0 + dj, k0 + dk
                    if all(0 <= u < self.N for u in (a, b, c2)):
                        best = min(best, self.d[a, b, c2])
        return best

    def astar(self, s, e):
        """26-connected A* over the clearance grid.

        Reused for the global route (use_global_bias = True: cost shaping and the
        diagonal chord guard) and for the small local grids of choke fixes (plain
        uniform cost - the box is tiny and isotropic there). vz penalises purely
        vertical steps: they create dives that later degenerate the up-vector and
        make the camera roll through gimbal configurations.
        """
        d = self.d
        m = self.margin
        h = lambda v: self.step * (abs(v[0] - e[0]) + abs(v[1] - e[1]) + abs(v[2] - e[2]))
        openq = [(h(s), 0.0, s)]
        came, g, closed = {s: None}, {s: 0.0}, set()
        neigh = [(di, dj, dk) for di in (-1, 0, 1) for dj in (-1, 0, 1) for dk in (-1, 0, 1)
                 if di or dj or dk]
        while openq:
            _, gc, v = heapq.heappop(openq)
            if v == e or v in closed:
                if v == e:
                    break
                continue
            closed.add(v)
            for di, dj, dk in neigh:
                t = (v[0] + di, v[1] + dj, v[2] + dk)
                if not all(0 <= u < self.N for u in t) or t in closed:
                    continue
                c = d[t]
                if c < m:
                    continue
                if self.use_global_bias and abs(di) + abs(dj) + abs(dk) >= 2 \
                        and self.mid_clear(v, t) < m * 0.92:
                    continue
                dist = self.step * (abs(di) + abs(dj) + abs(dk)) ** 0.5
                vz = 1.9 if abs(dk) and abs(dk) > max(abs(di), abs(dj)) else 1.0
                w = self.node_w(t, c) if self.use_global_bias else 1.0
                ng = gc + dist * w * vz
                if ng < g.get(t, 1e18):
                    g[t] = ng
                    came[t] = v
                    heapq.heappush(openq, (ng + h(t), ng, t))
        if e not in came:
            return None
        out = [e]
        while came[out[-1]] is not None:
            out.append(came[out[-1]])
        return out[::-1]

    def freest(self, seed):
        """Nearest grid cell passing the margin test. The requested start/end may
        be inside geometry or inside a wall (users type corners by hand), so the
        anchor is projected onto the free space instead of failing."""
        if self.d[seed] >= self.margin:
            return seed
        for r in range(1, 16):
            for di in range(-r, r + 1):
                for dj in range(-r, r + 1):
                    for dk in range(-r, r + 1):
                        t = (seed[0] + di, seed[1] + dj, seed[2] + dk)
                        if all(0 <= u < self.N for u in t) and self.d[t] >= self.margin:
                            return t
        return None

    @staticmethod
    def resample(P, ds):
        seg = np.linalg.norm(np.diff(P, axis=0), axis=1)
        L = np.concatenate([[0], np.cumsum(seg)])
        s = np.arange(0, L[-1], ds)
        return np.stack([np.interp(s, L, P[:, c]) for c in range(3)], axis=1)

    def route(self):
        """Chained A* over the clearance grid through all anchors.

        Without waypoints this is the original single start->end search. With
        waypoints the corridor is built segment by segment (start -> wp1 -> ...
        -> end) and each junction cell is the free-space projection of that
        anchor, so the polyline is guaranteed to visit them in the requested
        order; the exact coordinates are pinned onto the keys later (tracks())."""
        cells = []
        for i, a in enumerate(self.anchors):
            seed = self.vox(a)
            c = self.freest(seed)
            if c is None:
                raise SystemExit(f"route: no free space near anchor {i + 1}/{len(self.anchors)} "
                                 f"({a}); widen --grid-bounds or lower --de-thresh")
            if c != seed:
                proj = np.array([self.lo + self.step * u for u in c])
                vlog(1, f"route: anchor {i + 1} projected to free cell, offset "
                        f"{np.linalg.norm(proj - a):.4f}")
            cells.append(c)
        if self.wps:
            wd = self.de_eval(np.array(self.wps), "wpde")
            self.wp_free = wd >= 0
            for w, f in zip(self.wps, self.wp_free):
                note = ("free, will be pinned" if f else
                        "inside material at de-thresh, route passes as close as collision-free")
                log(f"waypoint [{w[0]:.4f} {w[1]:.4f} {w[2]:.4f}]: {note}")
        path = []
        for i in range(len(cells) - 1):
            seg = self.astar(cells[i], cells[i + 1])
            if seg is None:
                raise SystemExit(f"route: no connected void between anchor {i + 1} and "
                                 f"{i + 2} at this margin; lower --clearance/--de-thresh "
                                 f"or extend the grid")
            if self.wps:
                vlog(1, f"route: segment {i + 1}/{len(cells) - 1}: {len(seg)} nodes, "
                        f"straight {np.linalg.norm(self.anchors[i + 1] - self.anchors[i]):.3f}, "
                        f"detour {np.linalg.norm(np.diff(np.array(seg), axis=0, ) * self.step, axis=1).sum():.3f}")
            path.extend(seg if not path else seg[1:])
        P = np.array([[self.lo + self.step * v[0], self.lo + self.step * v[1],
                       self.lo + self.step * v[2]] for v in path])
        P = self.resample(P, 0.02)
        P = np.concatenate([[self.start], P, [self.end]])
        self.corridor = self.resample(P, 0.02)
        frac = float((np.abs(self.corridor).max(1) <= self.inside_r).mean())
        log(f"route: {len(path)} nodes -> {len(self.corridor)} pts, inside-fraction {frac:.2f}")

    # --------------------------------------------- stage 3: repair / chokes
    def repair(self):
        """Pull the dense polyline out of geometry using probe clouds.

        Every point whose DE is below `clear` gets a batch of candidate offsets
        (a random direction star plus the 6 axes); the batch is evaluated in ONE
        -D call together with the whole path. Points move to the best probe that
        itself passes the clearance, then a light moving average runs along the
        polyline. The loop is a fixed number of rounds because the smoothing
        re-introduces small violations on purpose (they are re-pulled next round);
        convergence means "bad count stopped dropping", checked by choke_fix after.
        """
        X = self.resample(self.corridor, self.DS)
        # splice the exact waypoint coordinates in at the nearest dense points:
        # the chained corridor only passes through the GRID-CELL projection of each
        # anchor (up to half a cell off), and pinning the key there later would
        # kink the spline enough to overshoot into geometry. A free, clear-passing
        # waypoint inserted here survives the probe rounds below (their bad-mask is
        # DE < clear) and becomes real corridor geometry, so tracks() pins onto a
        # point the collision pipeline already validated.
        for w in self.wps:
            X[int(np.argmin(np.linalg.norm(X - w, axis=1)))] = w
        dirs = self.probe_dirs
        r = max(2 * self.clear, 0.002)
        for rnd in range(8):
            cl = self.de_eval(X, f"rep{rnd}")
            bad = np.where(cl < self.clear)[0]
            if len(bad) == 0:
                log(f"repair: clean at round {rnd} (min {cl[cl >= 0].min():.6f})")
                break
            probes = (X[bad][:, None, :] + r * dirs[None, :, :]).reshape(-1, 3)
            pcl = self.de_eval(probes, f"prb{rnd}").reshape(len(bad), len(dirs))
            best = np.where(pcl.max(1) >= self.clear, pcl.argmax(1), -1)
            moved = int((best >= 0).sum())
            for bi, (idx, b) in enumerate(zip(bad, best)):
                if b >= 0:
                    X[idx] = probes[bi * len(dirs) + b]
            Xp = X.copy()
            X[3:-3] = (Xp[2:-4] + 2 * Xp[3:-3] + Xp[4:-2]) / 4.0
            log(f"repair: round {rnd} bad={len(bad)} moved={moved} min={cl.min():.6f}")
            vlog(2, f"   repair round {rnd}: median bad DE {np.median(cl[bad]):.6f}, "
                    f"probe radius {r:.6f}, stuck {len(bad) - moved}")
        self.corridor = X

    def choke_fix(self, rounds=5):
        """Where probes fail, reroute locally.

        Violations cluster into hot spots; each spot is replaced by a fresh A* on
        a small dense DE grid (reroute_span). A spot that survives every box size
        is a genuine passage limit at this threshold and is LEFT in place - the
        spline validation in stage 5 then pins keys around it as tightly as the
        geometry allows, which is exactly the "threading the needle" look."""
        X = self.corridor
        floor = 0.75 * self.clear
        for rnd in range(rounds):
            cl = self.de_eval(X, f"ch{rnd}")
            bad = np.where(cl < floor)[0]
            if len(bad) == 0:
                log(f"choke: clean (min {cl[cl >= 0].min():.6f})")
                break
            ranges = []
            b, p0 = int(bad[0]), int(bad[0])
            for i in bad[1:]:
                if i > p0 + 8:
                    ranges.append((b, p0))
                    b = i
                p0 = i
            ranges.append((b, p0))
            log(f"choke round {rnd}: {len(ranges)} hot spots")
            vlog(2, f"   choke ranges: {ranges}")
            for a, b2 in ranges:
                if not self.reroute_span(a, b2, floor):
                    log(f"   pinch at frame {a}: kept (passage limit at this threshold)")
        self.corridor = X

    def reroute_span(self, a, b2, floor):
        """Replace corridor points around a hot spot with a local fine-grid route.

        Anchors sit 30 dense points (~45 mm) before/after the spot so the splice
        is C0-continuous with the untouched corridor. Box size grows (0.05 -> 0.40)
        giving the mini-A* more room each attempt; the grid spacing (half/36) ends
        up finer than the global grid, which is the whole point - thin necks only
        become visible at this resolution."""
        X = self.corridor
        pre, post = max(a - 30, 1), min(b2 + 30, len(X) - 2)
        A, B = X[pre].copy(), X[post].copy()
        n = 72
        for half in (0.05, 0.15, 0.40):
            center = (A + B) / 2
            st = 2 * half / (n - 1)
            ax = center[0] + np.linspace(-half, half, n)
            ay = center[1] + np.linspace(-half, half, n)
            az = center[2] + np.linspace(-half, half, n)
            fn = os.path.join(self.wd, "loc.csv")
            out = os.path.join(self.wd, "loc_r.csv")
            with open(fn, "w") as f:
                for x in ax:
                    for y in ay:
                        f.write("".join(f"{x:.7f};{y:.7f};{z:.7f}\n" for z in az))
            self._call([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                        "-O", f"DE_thresh={self.de}"], f"local grid {half:.2f} ({n ** 3:,} pts)")
            d = np.zeros((n, n, n), dtype=np.float32)
            i = 0
            with open(out) as f:
                for line in f:
                    if line.startswith("#") or line.startswith("x;"):
                        continue
                    p = line.strip().split(";")
                    d.reshape(-1)[i] = (float(p[DEP_COL])
                                        if p[DEP_COL] and int(p[INSIDE_COL]) == 0 else 0.0)
                    i += 1
            os.remove(fn)
            os.remove(out)
            lo = center - half

            def vi(p, lo=lo, st=st):
                return tuple(min(max(int(round((v - lo[c2]) / st)), 0), n - 1)
                             for c2, v in enumerate(p))
            s, e = vi(A), vi(B)
            if min(d[s], d[e]) < floor:
                vlog(1, f"   reroute [{a},{b2}] box {half:.2f}: anchors below floor, skipped")
                continue
            saved = self.d, self.N, self.step, self.use_global_bias
            self.d, self.N, self.step, self.use_global_bias = d, n, st, False
            try:
                route = self.astar(s, e)
            finally:
                self.d, self.N, self.step, self.use_global_bias = saved
            if route is None:
                vlog(1, f"   reroute [{a},{b2}] box {half:.2f}: no connected route")
                continue
            vlog(1, f"   reroute [{a},{b2}] box {half:.2f}: route found, {len(route)} nodes")
            W = np.array([lo + st * np.array(v) for v in route])
            W[0], W[-1] = A, B
            new = self.resample(W, st * 0.5)
            m_out = post - pre + 1
            u = np.linspace(0, 1, m_out)
            nn = np.stack([np.interp(u, np.linspace(0, 1, len(new)), new[:, c2])
                           for c2 in range(3)], axis=1)
            X[pre:post + 1] = nn
            return True
        return False

    # ------------------------------------------------ stage 4: keys + tracks
    def compute_geometry(self):
        """Tangent field, signed horizontal curvature and the bank signal.

        The tangent is estimated with a lever window (symmetric difference over
        ~0.1 arc units) and then pre-smoothed: on a corridor that came from probe
        repair, the raw local turn direction is dominated by millimetre jitter,
        and a bank signal built from it flips sign inside corners (observed: the
        camera banks OUT of the turn). The lever must therefore exceed the jitter
        scale while staying under the radius of the real turns.
        """
        X = self.corridor
        n = len(X)
        lever = max(int(0.10 / self.DS), 4)
        T = np.zeros_like(X)
        for i in range(n):
            t = X[min(i + lever, n - 1)] - X[max(i - lever, 0)]
            T[i] = t / (np.linalg.norm(t) + 1e-12)
        kw = np.ones(9) / 9.0
        for c in range(3):
            T[:, c] = np.convolve(np.pad(T[:, c], 4, mode="edge"), kw, "valid")
        T /= np.linalg.norm(T, axis=1, keepdims=True)
        curv = np.zeros(n)
        roll = np.zeros(n)
        sd = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(X, axis=0), axis=1))])
        for i in range(n):
            t = T[i]
            r = np.cross(t, UP)
            rn = np.linalg.norm(r)
            if rn < 1e-6:
                continue
            r /= rn
            j = min(i + lever, n - 1)
            curv[i] = np.dot(T[j] - t, r) / max(sd[j] - sd[i], 1e-6)
            roll[i] = np.clip(self.a.bank_strength * curv[i],
                              -np.deg2rad(self.a.bank_max), np.deg2rad(self.a.bank_max))
        wsm = np.ones(121) / 121.0
        roll = np.convolve(np.pad(roll, 60, mode="edge"), wsm, "valid")
        self.X, self.T, self.roll, self.sd, self.curv = X, T, roll, sd, curv
        # dense clearance for the speed profile (-1 == inside -> treated as tightest)
        cd = self.de_eval(X, "clrdense")
        self.cdense = np.maximum(cd, 0.0)
        # free-room signal: raw DE alone cannot see that a wall-hugging corridor is
        # inside a big chamber (prefer-thin makes DE small there BY DESIGN), which is
        # why speed never rose in open stretches. Dilate the clearance grid and take
        # the geometric mean with the immediate DE: fast only when BOTH the point is
        # free and volume is reachable around it.
        rc = (max(2, int(round(self.a.room_radius / self.step))) if self.a.room_radius
              else max(5, int(round(10 * self.clear / self.step))))
        droom = self.room_field(rc)
        ci = np.array([self.vox(p) for p in X])
        room = droom[ci[:, 0], ci[:, 1], ci[:, 2]]
        self.croom = np.sqrt(self.cdense * np.maximum(room, self.cdense))
        vlog(1, f"geometry: room field radius {rc * self.step:.3f} "
                f"({rc} cells), corridor room p50 {np.median(room):.4f} "
                f"p90 {np.percentile(room, 90):.4f} vs DE p90 {np.percentile(self.cdense, 90):.4f}")

    def room_field(self, rc):
        """Box-max dilation of the clearance grid by +-rc cells (separable passes).
        Reads as: how much free volume can be reached from a cell, not how free the
        cell itself is. np.roll wraps at the borders - harmless, the outer rim is a
        20% padding ring of the sampling volume."""
        d = self.d
        for axis in range(3):
            acc = d
            for s in range(1, rc + 1):
                acc = np.maximum(acc, np.roll(d, s, axis=axis))
                acc = np.maximum(acc, np.roll(d, -s, axis=axis))
            d = acc
        return d

    def place_keys(self):
        """Clearance-adaptive key spacing.

        Sparse keys in open voids, dense keys in tight passages: the local step
        interpolates key_min_spacing (clearance at the hard limit) to
        key_max_spacing (widest void), driven by the same smoothed clearance
        signal that shapes the speed profile. --keys stays the budget the
        validation insertions may grow into. Speed is deliberately NOT encoded
        in the spacing (an earlier revision did that and produced 20x velocity
        steps at section boundaries): timing still comes from speed_profile()."""
        X = self.X
        n = len(X)
        w = max(int(self.a.speed_smooth / self.DS), 1)
        kern = np.ones(2 * w + 1) / (2 * w + 1)
        csm = np.convolve(np.pad(self.croom, w, mode="edge"), kern, "valid")[:n]
        c1 = self.clear
        # p90, not 5*max: on a slit-threaded corridor the raw maximum is one lucky
        # void and the old scale pinned u~0 everywhere, collapsing the placement to
        # "uniform at key_min_spacing" (observed: 466 keys at keys=300)
        c2 = max(10 * self.clear, float(np.percentile(csm, 90)), 1e-6)
        u = np.clip((csm - c1) / (c2 - c1), 0.0, 1.0)
        shape = self.a.key_min_spacing + (self.a.key_max_spacing - self.a.key_min_spacing) * u
        # relative profile scaled so the EXPECTED count is --keys: open stretches
        # lengthen and tight ones shorten around the same total, which keeps the
        # spacing window honest only as the min/max ratio, not as the absolute cost
        k = self.DS * float((1.0 / shape).sum()) / max(self.a.keys, 2)
        step = np.clip(shape * k, self.a.key_min_spacing, self.a.key_max_spacing)
        ds = float(np.median(step))  # nominal spacing, only for the head/tail merge
        keys = [0]
        i = 0
        while i < n - 1:
            i += max(int(step[i] / self.DS), 4)
            if i >= n - 2:
                break
            keys.append(i)
        keys.append(n - 1)
        # every waypoint gets a key at the corridor point closest to it, so the
        # spline is anchored there and tracks() can pin the exact coordinates
        self.wp_keys = []
        for w in self.wps:
            j = int(np.argmin(np.linalg.norm(X - w, axis=1)))
            self.wp_keys.append(j)
            keys.append(j)
        Kidx = np.array(sorted(set(keys)))
        # merge degenerate head/tail pieces: a leftover segment far shorter than ds
        # gets a clamped minimum sub-frame count and turns into a crawl right before
        # the terminal ease-out (a visible speed jolt at frame 0 / the last frames)
        min_arc = 0.4 * ds
        if len(Kidx) > 2 and np.linalg.norm(X[Kidx[1]] - X[Kidx[0]]) < min_arc:
            Kidx = np.delete(Kidx, 1)
        if len(Kidx) > 2 and np.linalg.norm(X[Kidx[-1]] - X[Kidx[-2]]) < min_arc:
            Kidx = np.delete(Kidx, -2)
        self.Kidx = Kidx
        log(f"keys: {len(self.Kidx)} placed (adaptive spacing {step.min():.3f}-{step.max():.3f}, "
            f"median {np.median(step):.3f})")
        self.speed_profile()

    def speed_profile(self):
        """framesPerKeyframe per key so that the flight speed follows the local
        clearance: slow in tight passages, fast in open ones. Keys are evenly
        spaced in arc length, therefore the SPEED becomes the shaped quantity;
        the profile is smooth because the underlying clearance is smoothed
        along the arc (--speed-smooth)"""
        cl = self.croom.reshape(-1)
        w = max(int(self.a.speed_smooth / self.DS), 1)
        kern = np.ones(2 * w + 1) / (2 * w + 1)
        csm = np.convolve(np.pad(cl, w, mode="edge"), kern, "valid")[:len(cl)]
        # map room signal to a speed multiplier: clear (the tightest allowed) ->
        # speed_min, c2 and wider -> speed_max; linear in between. c2 is the p90 of
        # the ACTUAL signal, not a multiple of its max: one lucky void used to
        # inflate the scale and clamp the whole corridor to speed_min (observed as
        # flat framesPerKeyframe ~44-46 in open stretches)
        c1 = self.clear
        c2 = max(10 * self.clear, float(np.percentile(csm, 90)), 1e-6)
        u = np.clip((csm[self.Kidx] - c1) / (c2 - c1), 0.0, 1.0)
        v = self.a.speed_min + (self.a.speed_max - self.a.speed_min) * u
        v = v + 1e-9
        arc = np.linalg.norm(self.X[self.Kidx[1:]] - self.X[self.Kidx[:-1]], axis=1)
        # time per segment = length / local speed; rescale so that the total
        # stays at the nominal (keys-1) x fpk frames regardless of the profile
        seg_time = arc / (0.5 * (v[:-1] + v[1:]))       # frames ~ time per segment
        total_target = (len(self.Kidx) - 1) * self.a.fpk
        sub = np.round(total_target * seg_time / seg_time.sum()).astype(int)
        np.clip(sub, self.a.fpk_min, self.a.fpk_max if self.a.fpk_max else 10 ** 6, out=sub)
        self.subframes = sub
        # per-frame speed profile for the report
        self.seg_speed = arc / np.maximum(sub, 1)

    def tracks(self):
        """Camera, target and camera_top key values.

        The up-vector uses a rotation-minimizing frame: each key's base is the
        previous base projected perpendicular to the current tangent, so it never
        twists on its own; dives stay stable (a fixed world UP degenerates when
        the tangent goes vertical). The airplane bank is then a small rotation of
        that base toward the side vector, signed by the turn direction. The target
        is a point on the corridor lookahead ahead, which also guarantees the view
        direction aims through already-validated free space, never at a wall."""
        X, T, roll, Kidx = self.X, self.T, self.roll, self.Kidx
        n = len(X)
        TOP, TGT = [], []
        prev = None
        for p, idx in enumerate(Kidx):
            t = T[idx]
            if prev is None:
                base = UP - np.dot(UP, t) * t
            else:
                base = prev - np.dot(prev, t) * t
            nb = np.linalg.norm(base)
            if nb < 1e-6:
                alt = np.array([1.0, 0.0, 0.0]) if abs(t[0]) < 0.9 else UP
                base = alt - np.dot(alt, t) * t
                nb = np.linalg.norm(base)
            base = base / nb
            rx = np.cross(t, base)
            rn = np.linalg.norm(rx)
            if rn > 1e-6:
                rx = rx / rn
            top = base * np.cos(roll[idx]) + rx * np.sin(roll[idx])
            top = top - np.dot(top, t) * t
            TOP.append(top / np.linalg.norm(top))
            prev = base
            if p == len(Kidx) - 1:
                dd = X[Kidx[-1]] - X[Kidx[-2]]
                TGT.append(X[Kidx[-1]] + 2.0 * self.a.lookahead * dd / np.linalg.norm(dd))
            else:
                j = idx
                while j < n - 1 and np.linalg.norm(X[j] - X[idx]) < self.a.lookahead:
                    j += 1
                TGT.append(X[j])
        K = X[Kidx].copy()
        K[0], K[-1] = self.start, self.end
        # pin the waypoint keys to the exact requested coordinates (a waypoint that
        # is inside the material at de-thresh was reported in route() and left to
        # the collision-free corridor instead)
        for i, w in enumerate(self.wps):
            if not self.wp_free[i]:
                continue
            j = int(np.argmin(np.abs(Kidx - self.wp_keys[i])))
            if 0 < j < len(Kidx) - 1:
                off = np.linalg.norm(K[j] - w)
                if off > 1e-4:
                    vlog(2, f"tracks: keyframe {j} pinned to waypoint {i + 1} "
                            f"(corridor was {off:.5f} off)")
                K[j] = w
        return K, np.array(TGT), np.array(TOP)

    # ------------------------------------------- stage 5: validate with MB
    def write_fract(self, K, TGT, TOP, path):
        """Append a [keyframes] section to a copy of the scene.

        Format notes (see src/settings.cpp DecodeAnimationSection):
        - vectors expand to one _x/_y/_z column per component, but the
          interpolation row has ONE morph name per column group;
        - frames must be numbered consecutively from 0;
        - column 2 is the framesPerKeyframe of the segment to the NEXT key
          (the value of the last row is ignored by the renderer)."""
        head = open(self.a.scene).read().rstrip("\n")
        lines = [head, "", "[keyframes]",
                 "frame;framesPerKeyframe;"
                 "main_camera_x;main_camera_y;main_camera_z;"
                 "main_target_x;main_target_y;main_target_z;"
                 "main_camera_top_x;main_camera_top_y;main_camera_top_z"]
        for k, (c, t, u) in enumerate(zip(K, TGT, TOP)):
            sub = int(self.subframes[k]) if k < len(self.subframes) else self.a.fpk
            cells = [str(k), str(sub)] + ["%.15g" % v for v in list(c) + list(t) + list(u)]
            lines.append(";".join(cells))
        lines.append("interpolation;morphAkima;morphAkima;morphAkima")
        lines.append("")
        with open(path, "w") as f:
            f.write("\n".join(lines))

    def export_path(self, fract, tag, s=None, e=None):
        out = os.path.join(self.wd, f"{tag}.chan")
        if os.path.exists(out):
            os.remove(out)
        cmd = [self.mb, "-n", "--export-camera-path", out, fract]
        if s is not None:
            cmd += ["-s", str(s), "-e", str(e)]
        self._call(cmd, f"camera path export {tag}" + ("" if s is None else f" [{s},{e}]"))
        return np.loadtxt(out)[:, 1:4]

    def split_segments(self, old, new, old_sub):
        """Rebuild the framesPerKeyframe rows so that every old segment keeps its total
        frame budget, divided among its replacement pieces proportionally to arc length.
        Because the sums stay identical, later segments begin on the same global frame
        as before - the alignment the windowed verification relies on. Returns
        (new subframes, {old segment index -> range of new row indices})."""
        X = self.X
        sub, seg_rows = [], {}
        for k in range(len(old) - 1):
            a, b = int(old[k]), int(old[k + 1])
            nodes = [a] + [v for v in new if a < v < b] + [b]
            arcs = np.linalg.norm(np.diff(X[nodes], axis=0), axis=1)
            s = int(old_sub[k])
            parts = np.maximum(np.round(s * arcs / arcs.sum()).astype(int), 1)
            # force sum(parts) == s without pushing any part below 1 frame
            over = int(parts.sum() - s)
            while over > 0:
                i = int(np.argmax(parts))
                if parts[i] <= 1:
                    break
                take = min(over, int(parts[i]) - 1)
                parts[i] -= take
                over -= take
            if over < 0:
                parts[int(np.argmax(parts))] -= over
            seg_rows[k] = range(len(sub), len(sub) + len(parts))
            sub.extend(int(v) for v in parts)
        return np.array(sub), seg_rows

    def affected_windows(self, seg_rows, margin=2):
        """Merge the frame ranges an insertion round can possibly change into a list
        of (first, last) inclusive windows: the split segments plus `margin` segments
        on each side, which is the widest footprint morphAkima can have (its kernel
        spans a few knots). Frames outside these windows interpolate to exactly the
        same positions as in the previous candidate, so re-probing them is wasted
        work."""
        touched = [k for k, r in seg_rows.items() if len(r) > 1]
        rows = set()
        nseg = len(seg_rows)
        for k in touched:
            for kk in range(max(0, k - margin), min(nseg, k + margin + 1)):
                rows.update(seg_rows[kk])
        starts = np.concatenate([[0], np.cumsum(self.subframes)])
        out = []
        for r in sorted(rows):
            lo, hi = int(starts[r]), int(starts[r + 1] - 1)
            if out and lo <= out[-1][1] + 1:
                out[-1] = (out[-1][0], hi)
            else:
                out.append((lo, hi))
        return out

    def flatten_approach(self, cand):
        """Re-shape the corridor around each waypoint pin so the camera MEETS the
        tight waypoint flat, not head-on into the wall.

        The failure this fixes: repair() pushes the corridor's neighbourhood off the
        geometry (DE >= clear), the pin drags one key back to the requested point -
        the polyline dives into the pinch and out again. Akima then overshoots on
        both sides of that kink and the frames graze exactly where the user asked to
        fly through (observed for waypoints within ~1e-3 of the surface).

        Method: fit the local DE gradient at the pin from a probe star, project the
        corridor's own approach direction onto the iso-DE TANGENT plane, and relocate
        the neighbour anchors onto that flat line at a few fractions of their current
        span (both senses) - first the plain pair, then, if the bend only shifted one
        chord downstream, a triple that extends the flat line past the exit neighbour.
        The pin never moves. Each variant is judged by the program on the surrounding
        frame window; the best variant stays, otherwise everything is restored."""
        cum = np.concatenate([[0], np.cumsum(self.subframes)])
        for i, w in enumerate(self.wps):
            if not self.wp_free[i]:
                continue
            j = int(np.argmin(np.abs(self.Kidx - self.wp_keys[i])))
            if j == 0 or j == len(self.Kidx) - 1:
                continue
            idx_p, idx_n = int(self.Kidx[j - 1]), int(self.Kidx[j + 1])
            old_p, old_n = self.X[idx_p].copy(), self.X[idx_n].copy()
            r0 = self.a.nudge_radius if self.a.nudge_radius else max(2 * self.clear, 0.002)
            vals = self.de_eval(np.vstack([w, w + r0 * self.probe_dirs]), f"flg{i}")
            if vals[0] < 0:
                continue
            g = 3.0 * ((np.maximum(vals[1:], 0.0) - vals[0])[:, None] * self.probe_dirs).mean(0)
            gn = float(np.linalg.norm(g))
            if gn < 1e-9:
                continue
            gh = g / gn
            a = old_n - old_p
            t = a - np.dot(a, gh) * gh
            tn = float(np.linalg.norm(t))
            if tn < 1e-6:
                continue
            th = t / tn
            span = 0.5 * (np.linalg.norm(old_p - w) + np.linalg.norm(old_n - w))
            lo = max(int(cum[j - 1]) - self.a.fpk, 0)
            hi = min(int(cum[min(j + 2, len(cum) - 1)]) + self.a.fpk, cum[-1] - 1)
            self.write_fract(*self.tracks(), cand)
            bcl = self.de_eval(self.export_path(cand, f"flb{i}", lo, hi), f"flbd{i}")
            base = int((bcl < self.fbad).sum())
            if base == 0:
                vlog(2, f"flatten: waypoint {i + 1} window already clean")
                continue
            idx_n2 = int(self.Kidx[j + 2]) if j + 2 < len(self.Kidx) else None
            orig = {idx_p: old_p, idx_n: old_n}
            if idx_n2 is not None:
                orig[idx_n2] = self.X[idx_n2].copy()
            best, best_move = base, None
            # first the plain pair; if the bend merely moved to the next chord
            # (observed at wp2: pair flattened 4->3, frames 0.02 downstream still
            # grazing), extend the flat line one key past the exit neighbour
            for wide in (False, True):
                if wide and idx_n2 is None:
                    continue
                for s in (0.7, 1.0, 1.4):
                    for sgn in (1, -1):
                        mv = {idx_p: w - sgn * th * span * s,
                              idx_n: w + sgn * th * span * s}
                        if wide:
                            mv[idx_n2] = w + sgn * th * span * s * 2.0
                        for k2, v2 in mv.items():
                            self.X[k2] = v2
                        self.write_fract(*self.tracks(), cand)
                        lc = self.de_eval(self.export_path(cand, f"flw{i}", lo, hi),
                                          f"flwd{i}")
                        n1 = int((lc < self.fbad).sum())
                        vlog(2, f"   flatten wp{i + 1} wide={wide} s={s:.1f} sign={sgn}: "
                                f"window inside {base}->{n1}")
                        if n1 < best:
                            best, best_move = n1, dict(mv)
                        if best == 0:
                            break
                    if best == 0:
                        break
                if best == 0:
                    break
            for k2, v2 in orig.items():
                self.X[k2] = v2
            if best_move is not None:
                for k2, v2 in best_move.items():
                    self.X[k2] = v2
                log(f"flatten: waypoint {i + 1} approach flattened "
                    f"(wide={len(best_move) > 2}), window inside {base}->{best}")

    def sample_local(self, center, half, n):
        """DE grid over a cube of side 2*half around center (n^3 samples, written in
        the same x-outer/y/z-inner order that the flat reshape below relies on)."""
        st = 2 * half / (n - 1)
        ax = center[0] + np.linspace(-half, half, n)
        ay = center[1] + np.linspace(-half, half, n)
        az = center[2] + np.linspace(-half, half, n)
        fn = os.path.join(self.wd, "loc.csv")
        out = os.path.join(self.wd, "loc_r.csv")
        with open(fn, "w") as f:
            for x in ax:
                for y in ay:
                    f.write("".join(f"{x:.7f};{y:.7f};{z:.7f}\n" for z in az))
        self._call([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                    "-O", f"DE_thresh={self.de}"], f"local grid {half:.3f} ({n ** 3:,} pts)")
        d = np.zeros((n, n, n), dtype=np.float32)
        i = 0
        with open(out) as f:
            for line in f:
                if line.startswith("#") or line.startswith("x;"):
                    continue
                p = line.strip().split(";")
                d.reshape(-1)[i] = (float(p[DEP_COL])
                                    if p[DEP_COL] and int(p[INSIDE_COL]) == 0 else 0.0)
                i += 1
        os.remove(fn)
        os.remove(out)
        return d, center - half, st

    def reroute_between(self, i0, i1, floor, half, n=121):
        """Fine-grid local A* between the FIXED corridor anchors X[i0], X[i1]:
        the same 26-connected search that built the global route, run on a small
        high-resolution box (no cost shaping, margin = floor). The found route is
        spliced into X[i0:i1+1] at the same index count, so every Kidx entry stays
        valid and the timing split below stays meaningful. Anchors only need the
        corridor clearance; the interior must pass `floor` (the visual margin)."""
        X = self.X
        A, B = X[i0].copy(), X[i1].copy()
        center = (A + B) / 2
        d, lo, st = self.sample_local(center, half, n)

        def vi(p):
            return tuple(min(max(int(round((v - lo[c]) / st)), 0), n - 1)
                         for c, v in enumerate(p))
        s, e = vi(A), vi(B)
        # anchors only have to be out of the material: the pocket they connect can be
        # narrower than --clearance (measured near wp2: corridor anchors sit at ~1.8e-4
        # while threading), and interior cells still face the full margin in astar
        if d[s] <= 0 or d[e] <= 0:
            return None
        saved = self.d, self.N, self.step, self.use_global_bias, self.margin
        self.d, self.N, self.step, self.use_global_bias, self.margin = d, n, st, False, floor
        try:
            route = self.astar(s, e)
        finally:
            self.d, self.N, self.step, self.use_global_bias, self.margin = saved
        if route is None:
            return None
        W = np.array([lo + st * np.array(v) for v in route])
        W[0], W[-1] = A, B
        new = self.resample(W, st * 0.5)
        m = i1 - i0 + 1
        u = np.linspace(0, 1, m)
        nn = np.stack([np.interp(u, np.linspace(0, 1, len(new)), new[:, c])
                       for c in range(3)], axis=1)
        X[i0:i1 + 1] = nn
        return nn

    def reroute_round(self, cand, cl, pos, tag):
        """Local re-planning pass for the persistent violation runs - the repair at
        the granularity the failures actually have. Key insertion only shortens the
        offending chord; nudge relocates single anchors; a run that survives both is
        a SEGMENT problem: the corridor and the chord between its keys cut across a
        ridge together. For every such run (largest first) the segment between the
        bracketing keys is re-searched on a fine local grid at the visual margin;
        on success two extra keyframes are taken from the new route so the spline
        actually follows the re-planned corridor, and the change stays only if the
        surrounding window export proves the improvement. Pinned corridor indices
        (start/end/waypoints) never land inside a replaced range - they split it.
        Runs are attempted worst-DE-first, short brackets included."""
        bad = np.where(cl < self.fbad)[0]
        runs = []
        g = [int(bad[0])]
        for i in bad[1:]:
            if i - g[-1] <= 12:
                g.append(int(i))
            else:
                runs.append((g[0], g[-1]))
                g = [int(i)]
        runs.append((g[0], g[-1]))
        # priority is what the EYE reports, not what a length sort finds: order the
        # runs by their worst DE (hard penetration -1 first, deepest hug next) and do
        # not skip short brackets - a one-frame graze at a pin is exactly the case a
        # local re-plan wins at (measured near wp1: 2 mm of offset buys 9e-4 of room)
        runs.sort(key=lambda r: float(cl[r[0]:r[1] + 1].min()))
        pinned = sorted({int(self.Kidx[0]), int(self.Kidx[-1])} |
                        {int(self.wp_keys[i]) for i in range(len(self.wps))
                         if self.wp_free[i]})
        starts = np.concatenate([[0], np.cumsum(self.subframes)])
        accepted = 0
        for (a, b2) in runs[:12]:
            mid = (a + b2) // 2
            q = int(np.searchsorted(starts, mid, side="right")) - 1
            q = min(max(q, 0), len(self.Kidx) - 2)
            i0, i1 = int(self.Kidx[q]), int(self.Kidx[q + 1])
            for p in pinned:
                if i0 < p < i1:
                    if (p - i0) <= (i1 - p):
                        i0 = p
                    else:
                        i1 = p
            if i1 - i0 < 2:
                continue
            Xb = self.X[i0:i1 + 1].copy()
            oldk, olds = self.Kidx.copy(), self.subframes.copy()
            new = set(oldk.tolist())
            # micro-reroute: the thin channels at issue here are millimetre-scale
            # (measured between keys 72/73: a 3e-4 pocket 2 mm off the chord, wall
            # elsewhere), so one A* over the whole bracket needs a lattice finer
            # than any feasible box allows. Split into sub-chords of ~10 mm arc,
            # each re-planned in its own tiny box with resolution derived from the
            # margin itself (cell step ~= fbad), and take keys at the sub boundaries.
            ns = max(2, int(round((i1 - i0) * self.DS / 0.010)))
            cuts = np.unique(np.linspace(i0, i1, ns + 1).astype(int))
            ok = True
            for sa, sb in zip(cuts[:-1], cuts[1:]):
                if sb - sa < 2:
                    continue
                dist = float(np.linalg.norm(self.X[sb] - self.X[sa]))
                half = max(8 * self.fbad, dist * 0.9)
                n = int(np.clip(round(2 * half / max(self.fbad, 4e-5)), 41, 181) | 1)
                # +st headroom: DE is 1-Lipschitz, so cell centres must clear the
                # margin by one lattice step for the edges between them to still
                # (approximately) clear it - the window check is the final judge
                if self.reroute_between(sa, sb, self.fbad + (2 * half / (n - 1)),
                                        half, n) is None:
                    ok = False
                    break
                for jn in range(sa + 1, sb, 2):
                    # ~3 mm key spacing along the replanned micro-channel: a 1.5e-4
                    # wide tube bends at mm radius, and sparser chords (the old two
                    # per sub) still corner-cut past the margin (measured: own 3->3
                    # with routes that existed)
                    if all(abs(jn - e) > 1 for e in new):
                        new.add(jn)
            if ok:
                self.Kidx = np.array(sorted(new))
                self.subframes, _ = self.split_segments(oldk, self.Kidx, olds)
                K, TGT, TOP = self.tracks()
                self.write_fract(K, TGT, TOP, cand)
                lo = max(a - 3 * self.a.fpk, 0)
                hi = min(b2 + 3 * self.a.fpk, len(pos) - 1)
                lp = self.export_path(cand, f"rrw{tag}_{a}", lo, hi)
                lc = self.de_eval(lp, f"rrv{tag}_{a}")
                own = lc[max(a - 2 - lo, 0):b2 + 3 - lo]
                base = int((cl[lo:hi + 1] < self.fbad).sum())
                n1 = int((lc < self.fbad).sum())
                vlog(2, f"   reroute run {a}-{b2} micro ({ns} cells): window "
                        f"{base}->{n1}, own {(own < self.fbad).sum()}")
                # any strict window improvement is kept and built on by the next
                # round; the all-or-nothing own-clean bar used to throw away real
                # progress (measured: run 3076-3082 went 10->8 and was reverted)
                if n1 < base:
                    log(f"  reroute: run {a}-{b2} micro-replanned ({ns} sub-boxes), "
                        f"window {base}->{n1}")
                    accepted += 1
                else:
                    self.X[i0:i1 + 1] = Xb
                    self.Kidx, self.subframes = oldk, olds
            else:
                self.X[i0:i1 + 1] = Xb
                self.Kidx, self.subframes = oldk, olds
                vlog(1, f"   reroute: run {a}-{b2}: no local route at this margin")
        return accepted

    def validate_loop(self, K, TGT, TOP):
        """Close the loop against the program itself.

        Candidate .fract -> --export-camera-path (the REAL per-frame interpolation,
        including the morph windowing quirks no local reimplementation is trusted
        to reproduce) -> -D over every rendered frame -> if any frame is inside,
        insert corridor keys at the violation spots (spacing gate relaxes each round).
        Insertions SPLIT the containing segment's frame budget proportionally to arc
        instead of re-deriving the speed profile: global frame alignment is preserved
        and morphAkima is local (+-2 segments per knot), so each round re-exports and
        re-probes only the affected frame windows instead of the whole animation.
        This is both much faster and monotone - a fixed graze stays fixed rather than
        reappearing under a new sampling phase. One final global pass confirms the
        locality assumption before the second repair round (nudge_round) relocates
        anchors that sit at the passage limit. The last validated set is what gets
        written to --out."""
        cand = os.path.join(self.wd, "candidate.fract")
        # pre-pass: shape the spline's entry and exit at each waypoint pin flat
        # against the local surface before anything else touches the tracks
        if self.wps:
            self.flatten_approach(cand)
            K, TGT, TOP = self.tracks()
        self.write_fract(K, TGT, TOP, cand)
        pos = self.export_path(cand, "path0")
        cl = self.de_eval(pos, "val0")
        log(f"validate: {len(pos)} frames, inside={int((cl < self.fbad).sum())}, "
            f"min={cl[cl >= 0].min():.6f}")
        rounds = 0
        cap = self.a.keys * 1.8
        while (cl < self.fbad).any() and rounds < 12 and len(self.Kidx) < cap:
            rounds += 1
            bad = np.where(cl < self.fbad)[0]
            ranges = []
            b, p0 = int(bad[0]), int(bad[0])
            for i in bad[1:]:
                if i > p0 + 6:
                    ranges.append((b, p0))
                    b = i
                p0 = i
            ranges.append((b, p0))
            # the gate is LOCAL: the old fixed arc table was tuned for uniform ~0.1
            # placement and killed insertion outright on an adaptively placed dense
            # corridor (a candidate mid-segment sits exactly half the span from both
            # neighbours, so a 0.015 gate never passed). Fraction of the containing
            # segment's span, relaxing each round.
            coef = (0.9, 0.9, 0.8, 0.8, 0.7, 0.7, 0.5, 0.5, 0.35, 0.35, 0.2, 0.2)[rounds - 1]
            old = self.Kidx
            new = set(old.tolist())
            added = []
            starts = np.concatenate([[0], np.cumsum(self.subframes)])
            for (a, c2) in ranges:
                mid = pos[(a + c2) // 2]
                # the corridor point nearest a violating frame must be taken ONLY
                # between the two keys bracketing that frame: a corridor that detours
                # around a ridge runs near the offending chord again on the far side,
                # and the global argmin happily inserts the key on the wrong branch
                q = int(np.searchsorted(starts, (a + c2) // 2, side="right")) - 1
                q = min(max(q, 0), len(old) - 2)
                w0, w1 = int(old[q]), int(old[q + 1])
                seg = self.X[w0:w1 + 1]
                j = w0 + int(np.argmin(np.linalg.norm(seg - mid, axis=1)))
                span = max(w1 - w0, 4)
                gate = max(3, int(span * coef / 2))
                for cand_i in (j, j - gate, j + gate):
                    if 0 < cand_i < len(self.X) - 1 and \
                       all(abs(cand_i - e) > gate for e in new):
                        new.add(cand_i)
                        added.append(cand_i)
            if not added:
                log(f"  insert round {rounds}: spacing gate accepts no further key, stopping")
                break
            self.Kidx = np.array(sorted(new))
            self.subframes, seg_rows = self.split_segments(old, self.Kidx, self.subframes)
            K, TGT, TOP = self.tracks()
            self.write_fract(K, TGT, TOP, cand)
            tot0 = int((cl < self.fbad).sum())
            checked = 0
            for (lo, hi) in self.affected_windows(seg_rows):
                lp = self.export_path(cand, f"ins{rounds}_{lo}", lo, hi)
                lc = self.de_eval(lp, f"insd{rounds}_{lo}")
                pos[lo:hi + 1] = lp
                cl[lo:hi + 1] = lc
                checked += hi - lo + 1
            log(f"  insert round {rounds}: +{len(added)} keys (total {len(self.Kidx)}), "
                f"inside {tot0}->{int((cl < self.fbad).sum())} "
                f"[windowed: {checked}/{len(pos)} frames], min={cl[cl >= 0].min():.6f}")
        # full-scope confirmation of the windowed rounds (Akima locality guard)
        if rounds:
            pos = self.export_path(cand, "pathF")
            cl = self.de_eval(pos, "valF")
            log(f"validate: full check: {len(pos)} frames, inside={int((cl < self.fbad).sum())}, "
                f"min={cl[cl >= 0].min():.6f}")
        # segment-granularity repair (before nudging points): persistent runs are
        # corridor+chord problems, re-search them locally at the visual margin
        for k in range(3):
            if (cl >= self.fbad).all():
                break
            if not self.reroute_round(cand, cl, pos, k):
                break
            K, TGT, TOP = self.tracks()
            self.write_fract(K, TGT, TOP, cand)
            pos = self.export_path(cand, f"rpf{k}")
            cl = self.de_eval(pos, f"rpv{k}")
            log(f"  reroute round {k}: inside={int((cl < self.fbad).sum())} "
                f"min={cl[cl >= 0].min():.6f}")
        # second repair round (key granularity): insertion fixed what it could; the
        # residual runs sit on corridor anchors that choke_fix deliberately kept at
        # the passage limit, and new keys would ride the same anchors. Greedily
        # relocate one anchor at a time into a locally free probe position, accepting
        # a move only when a LOCAL --export-camera-path window (still the real
        # interpolated frames, just clipped to the neighbourhood) comes back clean.
        # The timing (subframes) is deliberately frozen during this pass: re-deriving
        # it reshuffles the sampling phase and trades fixed grazes for new ones.
        for k in range(6):
            if (cl >= self.fbad).all():
                break
            n0 = int((cl < self.fbad).sum())
            moves = self.nudge_round(cand, cl, pos, k)
            if not moves:
                break
            K, TGT, TOP = self.tracks()
            self.write_fract(K, TGT, TOP, cand)
            pos = self.export_path(cand, f"npa{k}")
            cl = self.de_eval(pos, f"nudval{k}")
            n1 = int((cl < self.fbad).sum())
            if n1 >= n0:
                for idx, old, wp_i, old_w in moves:
                    self.X[idx] = old
                    if wp_i is not None:
                        self.wps[wp_i] = old_w
                K, TGT, TOP = self.tracks()
                self.write_fract(K, TGT, TOP, cand)
                log(f"  nudge round {k}: {len(moves)} accepted locally, "
                    f"global {n0}->{n1}, rolled back")
                break
            log(f"  nudge round {k}: moved={len(moves)} inside={n0}->{n1} "
                f"min={cl[cl >= 0].min():.6f}")
        # keep the validated tracks as the deliverable
        self.write_fract(K, TGT, TOP, self.a.out)
        return K, TGT, TOP, cl, pos

    def nudge_round(self, cand, cl, pos, tag):
        """One greedy pass over the persistent violation runs. For each run the two
        nearest unpinned corridor anchors (start/end/waypoint keys hold user
        coordinates) are offered to the probe star with a radius ladder (r, 3r, 9r);
        every candidate is verified by exporting only the surrounding frame window and
        re-checking it with -D, so a move is accepted only when the program itself
        confirms the run became collision-free. If nothing clears the run and
        --wp-nudge is set, the waypoint pin is offered as the last resort. Returns
        [(anchor idx, old anchor, wp index or None, old wp), ...]."""
        bad = np.where(cl < self.fbad)[0]
        runs = []
        g = [int(bad[0])]
        for i in bad[1:]:
            if i - g[-1] <= 8:
                g.append(int(i))
            else:
                runs.append((g[0], g[-1]))
                g = [int(i)]
        runs.append((g[0], g[-1]))
        pinned = {0, len(self.Kidx) - 1}
        for wk in getattr(self, "wp_keys", []):
            pinned.add(int(np.argmin(np.abs(self.Kidx - wk))))
        r0 = self.a.nudge_radius if self.a.nudge_radius else max(2 * self.clear, 0.002)
        win = 3 * self.a.fpk
        moves = []
        for n, (a, b2) in enumerate(runs):
            mid = pos[(a + b2) // 2]
            lo, hi = max(a - win, 0), min(b2 + win, len(pos) - 1)
            # neighbouring runs may share this window, so "window clean" is not the
            # bar: the run's own frames must end collision-free and the window must
            # not collect more violations than it had before the move
            base = int((cl[lo:hi + 1] < self.fbad).sum())
            order = np.argsort(np.linalg.norm(self.X[self.Kidx] - mid, axis=1))
            slots = [int(j) for j in order if int(j) not in pinned][:2]
            accepted = False
            for slot in slots:
                idx = int(self.Kidx[slot])
                for r in (r0, 3 * r0, 9 * r0):
                    mv = self._probe_move(cand, n, tag, idx, a, b2, lo, hi, base, r)
                    if mv:
                        moves.append(mv)
                        accepted = True
                        break
                if accepted:
                    break
            if not accepted and self.a.wp_nudge > 0:
                res = self._wp_fallback(cand, n, tag, mid, a, b2, lo, hi, base)
                if res:
                    mv, i, old_w = res
                    self.wps[i] = self.X[mv[0]].copy()
                    moves.append((mv[0], mv[1], i, old_w))
        return moves

    def _probe_move(self, cand, n, tag, idx, a, b2, lo, hi, base, r):
        """Offer X[idx] relocated along the locally analysed clearance field, then
        verify each candidate on the real frames of the local window. The star around
        the anchor is sampled once; from the symmetric samples the local DE gradient
        is fitted (least squares over directional derivatives), so the first moves
        go UP the clearance hill instead of trusting one lucky star direction, and a
        second, longer ascent step refines from the new point. Raw best-star probes
        stay as fallback candidates - they catch free pockets the linear model misses
        (concave alcoves). First candidate whose run goes clean and whose window does
        not worsen wins; otherwise X[idx] is restored."""
        old = self.X[idx].copy()
        vals = self.de_eval(np.vstack([old, old + r * self.probe_dirs]), f"ndp{n}{tag}")
        d0, d = max(vals[0], 0.0), np.maximum(vals[1:], 0.0)
        # isotropic unit-star identity: E[(DE_i - DE_0) * u_i] = g/3, so g = 3*mean(...)
        g = 3.0 * ((d - d0)[:, None] * self.probe_dirs).mean(axis=0)
        gn = float(np.linalg.norm(g))
        cands = []
        if gn > 1e-12:
            u = g / gn
            cands += [old + r * u, old + 2.0 * r * u]
            vlog(2, f"   nudge run {n} r={r:.5f}: |grad DE| {gn / r:.3f}/unit toward "
                    f"{np.round(u, 2)}")
        for pi in np.argsort(-d)[:2]:
            if vals[1 + int(pi)] >= self.clear:
                cands.append(old + r * self.probe_dirs[pi])
        for new in cands:
            self.X[idx] = new
            K, TGT, TOP = self.tracks()
            self.write_fract(K, TGT, TOP, cand)
            lp = self.export_path(cand, f"ndl{n}{tag}", lo, hi)
            lc = self.de_eval(lp, f"ndlv{n}{tag}")
            own = lc[max(a - 2 - lo, 0):b2 + 3 - lo]
            nok = int((lc < self.fbad).sum())
            vlog(2, f"   nudge run {n} cand {np.round(new - old, 5)}: "
                    f"window inside {base}->{nok}, own {(own < self.fbad).sum()}")
            if (own < self.fbad).sum() == 0 and nok <= base:
                vlog(1, f"   nudge: run {a}-{b2} cleared, anchor {idx} shifted "
                        f"{np.linalg.norm(new - old):.5f} up the clearance gradient")
                return (idx, old, None, None)
        self.X[idx] = old
        return None

    def _wp_fallback(self, cand, n, tag, mid, a, b2, lo, hi, base):
        """Last resort for a run that hugs a pinned waypoint: nudge the pin itself by
        up to --wp-nudge, with the same windowed proof. Only considered after every
        neighbour move failed, and the shift lands in the report's waypoint_shift.
        The probe must move the waypoint AND its corridor anchor together: tracks()
        re-pins the key from self.wps, so verifying an anchor-only shift would prove
        a configuration the final tracks() never produces."""
        for i, w in enumerate(self.wps):
            if np.linalg.norm(mid - w) > 5 * self.a.wp_nudge:
                continue
            slot = int(np.argmin(np.abs(self.Kidx - self.wp_keys[i])))
            idx = int(self.Kidx[slot])
            d = self.de_eval(w + self.a.wp_nudge * self.probe_dirs, f"ndw{n}{tag}")
            for pi in np.argsort(-d)[:2]:
                if d[pi] < self.clear:
                    break
                new = w + self.a.wp_nudge * self.probe_dirs[pi]
                self.X[idx] = new
                self.wps[i] = new
                K, TGT, TOP = self.tracks()
                self.write_fract(K, TGT, TOP, cand)
                lp = self.export_path(cand, f"ndwl{n}{tag}", lo, hi)
                lc = self.de_eval(lp, f"ndwlv{n}{tag}")
                own = lc[max(a - 2 - lo, 0):b2 + 3 - lo]
                nok = int((lc < self.fbad).sum())
                vlog(2, f"   nudge run {n} WPIN{i + 1} r={self.a.wp_nudge:.5f} probe "
                        f"{int(pi)} (de {d[pi]:.6f}): window inside {base}->{nok}, "
                        f"own {(own < self.fbad).sum()}")
                if (own < self.fbad).sum() == 0 and nok <= base:
                    log(f"   nudge: waypoint {i + 1} moved by "
                        f"{np.linalg.norm(new - w):.5f} to clear run {a}-{b2}")
                    return (idx, w.copy()), i, w.copy()
            self.X[idx] = w
            self.wps[i] = w
        return None

    # ------------------------------------------------------ stage 6: report
    def report(self, cl, pos):
        inside_frac = float((np.abs(pos).max(1) <= self.inside_r).mean())
        runs = []
        c = 0
        for v in np.abs(pos).max(1) <= self.inside_r:
            if v:
                c += 1
            elif c:
                runs.append(c)
                c = 0
        runs.append(c)
        stats = {
            "keyframes": int(len(self.Kidx)),
            "frames": int(len(pos)),
            "waypoints": len(self.wps),
            "waypoints_pinned": int(sum(bool(f) for f in getattr(self, "wp_free", []))),
            "fpk_range": [int(self.subframes.min()), int(self.subframes.max())],
            "de_thresh": self.de,
            "inside_violations": int((cl < self.fbad).sum()),
            "validation_margin": self.fbad,
            "hard_penetrations": int((cl < 0).sum()),
            "min_clearance": float(cl[cl >= 0].min()),
            "inside_fraction": round(inside_frac, 3),
            "longest_inside_run_frames": int(max(runs)),
            "output": self.a.out,
        }
        # how close the REAL interpolated path passes to each requested waypoint
        if self.wps_req:
            stats["waypoint_hit_deviation"] = [
                round(float(np.linalg.norm(pos - w, axis=1).min()), 6) for w in self.wps_req]
            stats["waypoint_shift"] = [round(float(np.linalg.norm(w - q)), 6)
                                       for w, q in zip(self.wps, self.wps_req)]
        # measured flight speed from the real exported frames, and its smoothness
        v = np.linalg.norm(np.diff(pos, axis=0), axis=1)
        jump = float(np.abs(np.diff(v)).max() / max(v.mean(), 1e-12))
        stats["speed_per_frame"] = [round(float(v.min()), 6), round(float(v.mean()), 6),
                                    round(float(v.max()), 6)]
        stats["max_speed_jump_fraction"] = round(jump, 3)
        log("\n== report ==")
        log(json.dumps(stats, indent=2))
        return stats


def main():
    args = parse_args()
    global VERBOSITY
    VERBOSITY = args.verbose
    if not os.path.exists(args.scene):
        raise SystemExit(f"scene not found: {args.scene}")
    fl = Flythrough(args)
    fl.build_grid()
    fl.route()
    fl.repair()
    fl.choke_fix()
    fl.compute_geometry()
    fl.place_keys()
    K, TGT, TOP = fl.tracks()
    K, TGT, TOP, cl, pos = fl.validate_loop(K, TGT, TOP)
    stats = fl.report(cl, pos)

    if args.test_frames:
        for fr in args.test_frames.split(","):
            fr = int(fr)
            rdir = os.path.join(fl.wd, f"render_{fr}")
            os.makedirs(rdir, exist_ok=True)
            subprocess.run(
                [args.mandelbulber2, "-n", "-K", "-r", args.render_res,
                 "-s", str(fr), "-e", str(fr + 1),
                 "-O", f"anim_keyframe_dir={rdir}/", args.out],
                capture_output=True, env=fl._env())
            log(f"test render frame {fr} -> {rdir}/")

    sys.exit(0 if stats["inside_violations"] == 0 else 1)


if __name__ == "__main__":
    main()
