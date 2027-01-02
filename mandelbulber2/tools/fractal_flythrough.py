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
     bias toward thin passages and toward staying inside a radius)
  3. polyline repair against the continuous DE + local A* reroute of chokes
  4. curvature-adaptive keyframe placement + target/up-vector tracks
  5. write a candidate .fract, export its REAL interpolated frames, verify and
     insert keys at violations until clean (uses the program as the oracle,
     so no spline reimplementation is needed)
  6. report; optionally render test frames

The collision criterion is absolute: with `-O DE_thresh=<v>` the "inside"
column of the points export means literally "distance to the surface <= v",
independent of image resolution (src/distance_points_export.cpp).

Example (mandelbox, extreme slit threading):
  fractal_flythrough.py --scene mandelbox.fract --out mandelbox_fly.fract \
      --start 3,-3,3 --end -3,3,-3 --keys 120 --de-thresh 1e-5 \
      --clearance 1.6e-3 --inside-radius 1.5

Requires: mandelbulber2 >= 2.36 CLI (-D, --export-camera-path) and numpy.
"""

import argparse
import heapq
import json
import os
import subprocess
import sys
import textwrap

import numpy as np

DEP_COL, INSIDE_COL = 4, 7  # result CSV: x;y;z;frame;distance;iters;object_id;inside
UP = np.array([0.0, 0.0, 1.0])


def log(msg):
    print(msg, flush=True)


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
    p.add_argument("--keys", type=int, default=100, help="approximate keyframe count")
    p.add_argument("--fpk", type=int, default=100, help="frames per keyframe")
    p.add_argument("--de-thresh", type=float, default=1e-3,
                   help="absolute threshold: 'inside' means DE <= this; the physical "
                        "'never inside the material' criterion of the whole pipeline")
    p.add_argument("--clearance", type=float, default=None,
                   help="target minimum DE of the final path (default 40 x de-thresh)")
    p.add_argument("--grid", type=int, default=176, help="clearance grid resolution per axis")
    p.add_argument("--grid-bounds", default=None,
                   help="optional 'lo,hi' override; default +/-1.2 x max corner of start/end")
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
        self.wd = args.workdir or os.path.join(
            os.environ.get("TMPDIR", "/tmp"), f"flythrough_{os.getpid()}")
        os.makedirs(self.wd, exist_ok=True)
        self.start = np.array([float(v) for v in args.start.split(",")])
        self.end = np.array([float(v) for v in args.end.split(",")])
        # "inside the outline" is defined by a cube of max(|coord|) <= inside_r;
        # default sits comfortably inside the corner formed by start/end
        corner = min(np.abs(self.start).max(), np.abs(self.end).max())
        self.inside_r = args.inside_radius if args.inside_radius is not None else 0.75 * corner
        # A* passage-width cost saturation (see node_w)
        self.thin_w = args.prefer_thin if args.prefer_thin is not None else 2.5 * self.clear
        # the A* acceptance margin must sit ABOVE the repair clearance, otherwise the
        # route dives into passages the probe repair can never pull out of
        self.margin = 2.5 * self.clear
        ext = max(np.abs(self.start).max(), np.abs(self.end).max()) * 1.2
        if args.grid_bounds:
            self.lo, self.hi = (float(v) for v in args.grid_bounds.split(","))
        else:
            self.lo, self.hi = -ext, ext
        self.N = args.grid
        self.step = (self.hi - self.lo) / (self.N - 1)
        self.DS = 0.0015  # dense corridor spacing (points per unit arc = 1/DS)
        self.use_global_bias = True

    # ------------------------------------------------------------- plumbing
    def _env(self):
        return {"LC_ALL": "C", "HOME": os.environ.get("HOME", "/root"), "PATH": "/usr/bin:/bin"}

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
        subprocess.run([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                        "-O", f"DE_thresh={self.de}"],
                       capture_output=True, check=True, env=self._env())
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
        cache = os.path.join(self.wd, "clearance.npy")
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
        subprocess.run([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                        "-O", f"DE_thresh={self.de}"], capture_output=True, check=True,
                       env=self._env())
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
        s = self.freest(self.vox(self.start))
        e = self.freest(self.vox(self.end))
        if s is None or e is None:
            raise SystemExit("route: no free space near the given start/end; "
                             "widen --grid-bounds or lower --de-thresh")
        path = self.astar(s, e)
        if path is None:
            raise SystemExit("route: no connected void between start and end at this margin; "
                             "lower --clearance/--de-thresh or extend the grid")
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
        dirs = np.random.default_rng(7).normal(size=(24, 3))
        dirs = np.concatenate([dirs, -dirs, np.eye(3), -np.eye(3)])
        dirs /= np.linalg.norm(dirs, axis=1, keepdims=True)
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
            for bi, (idx, b) in enumerate(zip(bad, best)):
                if b >= 0:
                    X[idx] = probes[bi * len(dirs) + b]
            Xp = X.copy()
            X[3:-3] = (Xp[2:-4] + 2 * Xp[3:-3] + Xp[4:-2]) / 4.0
            log(f"repair: round {rnd} bad={len(bad)} min={cl.min():.6f}")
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
            subprocess.run([self.mb, "-n", "-D", fn, "-o", out, self.a.scene,
                            "-O", f"DE_thresh={self.de}"], capture_output=True, check=True,
                           env=self._env())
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
                continue
            saved = self.d, self.N, self.step, self.use_global_bias
            self.d, self.N, self.step, self.use_global_bias = d, n, st, False
            try:
                route = self.astar(s, e)
            finally:
                self.d, self.N, self.step, self.use_global_bias = saved
            if route is None:
                continue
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

    def place_keys(self):
        """Uniform arc-length key spacing.

        Speed is deliberately NOT encoded in the spacing (an earlier revision did
        that and produced 20x velocity steps at section boundaries): keys are
        evenly spaced for geometric fidelity, and the timing comes from the
        per-key framesPerKeyframe values in speed_profile()."""
        X = self.X
        total = self.sd[-1]
        ds = min(max(total / max(self.a.keys, 2), self.a.key_min_spacing),
                 self.a.key_max_spacing)
        n = len(X)
        keys = [0]
        i = 0
        while i < n - 1:
            i += int(ds / self.DS)
            if i >= n - 2:
                break
            keys.append(i)
        keys.append(n - 1)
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
        log(f"keys: {len(self.Kidx)} placed (uniform spacing {ds:.3f})")
        self.speed_profile()

    def speed_profile(self):
        """framesPerKeyframe per key so that the flight speed follows the local
        clearance: slow in tight passages, fast in open ones. Keys are evenly
        spaced in arc length, therefore the SPEED becomes the shaped quantity;
        the profile is smooth because the underlying clearance is smoothed
        along the arc (--speed-smooth)"""
        cl = self.cdense.reshape(-1)
        w = max(int(self.a.speed_smooth / self.DS), 1)
        kern = np.ones(2 * w + 1) / (2 * w + 1)
        csm = np.convolve(np.pad(cl, w, mode="edge"), kern, "valid")[:len(cl)]
        # map clearance to a speed multiplier: clear (the tightest allowed) ->
        # speed_min, c2 and wider -> speed_max; linear in between
        c1 = self.clear
        c2 = max(10 * self.clear, 5 * csm.max(), 1e-6)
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

    def export_path(self, fract, tag):
        out = os.path.join(self.wd, f"{tag}.chan")
        if os.path.exists(out):
            os.remove(out)
        subprocess.run([self.mb, "-n", "--export-camera-path", out, fract],
                       capture_output=True, check=True, env=self._env())
        return np.loadtxt(out)[:, 1:4]

    def validate_loop(self, K, TGT, TOP):
        """Close the loop against the program itself.

        Candidate .fract -> --export-camera-path (the REAL per-frame interpolation,
        including the morph windowing quirks no local reimplementation is trusted
        to reproduce) -> -D over every rendered frame -> if any frame is inside,
        insert corridor keys at the violation spots (spacing gate relaxes each round)
        and re-derive the speed profile. Repeat until clean or the key budget runs
        out; the last validated set is what gets written to --out."""
        cand = os.path.join(self.wd, "candidate.fract")
        self.write_fract(K, TGT, TOP, cand)
        pos = self.export_path(cand, "path0")
        cl = self.de_eval(pos, "val0")
        log(f"validate: {len(pos)} frames, inside={int((cl < 0).sum())}, "
            f"min={cl[cl >= 0].min():.6f}")
        rounds = 0
        cap = self.a.keys * 1.8
        while (cl < 0).any() and rounds < 8 and len(self.Kidx) < cap:
            rounds += 1
            bad = np.where(cl < 0)[0]
            ranges = []
            b, p0 = int(bad[0]), int(bad[0])
            for i in bad[1:]:
                if i > p0 + 6:
                    ranges.append((b, p0))
                    b = i
                p0 = i
            ranges.append((b, p0))
            gate = max(int((0.015, 0.015, 0.008, 0.008, 0.005, 0.005, 0.003, 0.003)[rounds - 1]
                           / self.DS), 3)
            new = set(self.Kidx.tolist())
            for (a, c2) in ranges:
                mid = pos[(a + c2) // 2]
                j = int(np.argmin(np.linalg.norm(self.X - mid, axis=1)))
                for cand_i in (j, j - gate, j + gate):
                    if 0 < cand_i < len(self.X) - 1 and \
                       all(abs(cand_i - e) > gate for e in new):
                        new.add(cand_i)
            self.Kidx = np.array(sorted(new))
            self.speed_profile()
            K, TGT, TOP = self.tracks()
            self.write_fract(K, TGT, TOP, cand)
            pos = self.export_path(cand, f"path{rounds}")
            cl = self.de_eval(pos, f"val{rounds}")
            log(f"  insert round {rounds}: keys={len(self.Kidx)} inside={int((cl < 0).sum())} "
                f"min={cl[cl >= 0].min():.6f}")
        # keep the validated tracks as the deliverable
        self.write_fract(K, TGT, TOP, self.a.out)
        return K, TGT, TOP, cl, pos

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
            "fpk_range": [int(self.subframes.min()), int(self.subframes.max())],
            "de_thresh": self.de,
            "inside_violations": int((cl < 0).sum()),
            "min_clearance": float(cl[cl >= 0].min()),
            "inside_fraction": round(inside_frac, 3),
            "longest_inside_run_frames": int(max(runs)),
            "output": self.a.out,
        }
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
