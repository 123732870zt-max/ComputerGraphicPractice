"""
Procedural tileable texture generator for WM9M2-15 3DGameTest (Phase 5+).
Generates matched Albedo (sRGB) and Tangent-Space Normal Map (DirectX +v down, linear UNORM)
PNG pairs with 100% original procedural math (no external assets required).
"""
import math
import os
import random
from PIL import Image

OUT_DIR = os.path.dirname(os.path.abspath(__file__))


def clamp01(x: float) -> float:
    return 0.0 if x < 0.0 else (1.0 if x > 1.0 else x)


def smoothstep(e0: float, e1: float, x: float) -> float:
    t = clamp01((x - e0) / (e1 - e0))
    return t * t * (3.0 - 2.0 * t)


def make_value_noise_grid(n: int, seed: int):
    rng = random.Random(seed)
    return [[rng.random() for _ in range(n)] for _ in range(n)]


def sample_tile_noise(grid, u: float, v: float) -> float:
    n = len(grid)
    x = (u % 1.0) * n
    y = (v % 1.0) * n
    x0 = int(math.floor(x)) % n
    y0 = int(math.floor(y)) % n
    x1 = (x0 + 1) % n
    y1 = (y0 + 1) % n
    fx = x - math.floor(x)
    fy = y - math.floor(y)
    fx = fx * fx * (3.0 - 2.0 * fx)
    fy = fy * fy * (3.0 - 2.0 * fy)
    a = grid[y0][x0] * (1.0 - fx) + grid[y0][x1] * fx
    b = grid[y1][x0] * (1.0 - fx) + grid[y1][x1] * fx
    return a * (1.0 - fy) + b * fy


def fbm_tile(grids, u: float, v: float) -> float:
    val = 0.0
    amp = 0.5
    norm = 0.0
    for g in grids:
        val += sample_tile_noise(g, u, v) * amp
        norm += amp
        amp *= 0.5
    return val / norm


def height_to_normal_png(heights, size: int, strength: float, out_path: str):
    """
    [Imaging.pdf P56] Channel-packed Normal + Height (_nh) PNG:
      RGB = DirectX tangent-space normal (T=+u right, B=+v down, N=+outward)
      A   = Normalized heightfield [0..255] for Parallax Occlusion Mapping (Brief #11)
    """
    h_min = min(min(row) for row in heights)
    h_max = max(max(row) for row in heights)
    h_span = max(h_max - h_min, 1e-6)

    img = Image.new("RGBA", (size, size))
    px = img.load()
    for y in range(size):
        ym = (y - 1) % size
        yp = (y + 1) % size
        for x in range(size):
            xm = (x - 1) % size
            xp = (x + 1) % size
            # Sobel-like gradient for crisp bevels
            dh_du = (
                (heights[ym][xp] + 2.0 * heights[y][xp] + heights[yp][xp]) -
                (heights[ym][xm] + 2.0 * heights[y][xm] + heights[yp][xm])
            ) * 0.25
            dh_dv = (
                (heights[yp][xm] + 2.0 * heights[yp][x] + heights[yp][xp]) -
                (heights[ym][xm] + 2.0 * heights[ym][x] + heights[ym][xp])
            ) * 0.25

            nx = -dh_du * strength
            ny = -dh_dv * strength
            nz = 1.0
            inv_len = 1.0 / math.sqrt(nx * nx + ny * ny + nz * nz)
            r = int(clamp01(nx * inv_len * 0.5 + 0.5) * 255.0 + 0.5)
            g = int(clamp01(ny * inv_len * 0.5 + 0.5) * 255.0 + 0.5)
            b = int(clamp01(nz * inv_len * 0.5 + 0.5) * 255.0 + 0.5)
            a = int(clamp01((heights[y][x] - h_min) / h_span) * 255.0 + 0.5)
            px[x, y] = (r, g, b, a)
    img.save(out_path)


def generate_stone_tiles(prefix: str, size: int, cols: int, rows: int, stagger: bool,
                         stone_rgb, mortar_rgb, bevel_w: float, groove_w: float,
                         normal_strength: float, seed: int):
    grids = [make_value_noise_grid(n, seed + idx * 17) for idx, n in enumerate([8, 16, 32, 64])]
    cell_rng = random.Random(seed + 999)
    cell_tint = [[(cell_rng.uniform(-0.07, 0.07)) for _ in range(cols)] for _ in range(rows)]

    albedo = Image.new("RGBA", (size, size))
    apx = albedo.load()
    heights = [[0.0] * size for _ in range(size)]

    for y in range(size):
        v = y / size
        row_f = v * rows
        row_i = int(math.floor(row_f)) % rows
        lv = row_f - math.floor(row_f)

        for x in range(size):
            u = x / size
            u_shift = (u + (0.5 / cols if (stagger and (row_i % 2 == 1)) else 0.0)) % 1.0
            col_f = u_shift * cols
            col_i = int(math.floor(col_f)) % cols
            lu = col_f - math.floor(col_f)

            n_val = fbm_tile(grids, u, v)
            # Subtle wavy edges on stone mortar
            edge_u = min(lu, 1.0 - lu) + (n_val - 0.5) * 0.015
            edge_v = min(lv, 1.0 - lv) + (n_val - 0.5) * 0.015
            edge = min(edge_u, edge_v)

            block_h = smoothstep(groove_w, groove_w + bevel_w, edge)
            # Add chiseled surface micro-relief + slight pillowing
            micro = (n_val - 0.5) * 0.24
            h = block_h * 0.85 + micro * (0.25 + 0.75 * block_h)
            heights[y][x] = h

            tint = cell_tint[row_i][col_i] + (n_val - 0.5) * 0.16
            # Darken crevices (AO in mortar)
            ao = 0.55 + 0.45 * block_h
            r = clamp01((mortar_rgb[0] * (1.0 - block_h) + (stone_rgb[0] + tint) * block_h) * ao)
            g = clamp01((mortar_rgb[1] * (1.0 - block_h) + (stone_rgb[1] + tint) * block_h) * ao)
            b = clamp01((mortar_rgb[2] * (1.0 - block_h) + (stone_rgb[2] + tint) * block_h) * ao)
            apx[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), 255)

    albedo.save(os.path.join(OUT_DIR, f"{prefix}_albedo.png"))
    height_to_normal_png(heights, size, normal_strength, os.path.join(OUT_DIR, f"{prefix}_normal.png"))
    print(f"Generated {prefix}_albedo.png & {prefix}_normal.png ({size}x{size})")


def generate_relic_carved(prefix: str, size: int, seed: int):
    """Carved bronze/terracotta concentric relief pattern ideal for testing Normal Mapping on Cube & Sphere."""
    grids = [make_value_noise_grid(n, seed + idx * 31) for idx, n in enumerate([8, 16, 32, 64])]
    albedo = Image.new("RGBA", (size, size))
    apx = albedo.load()
    heights = [[0.0] * size for _ in range(size)]

    for y in range(size):
        v = y / size
        for x in range(size):
            u = x / size
            n_val = fbm_tile(grids, u, v)
            du = u - 0.5
            dv = v - 0.5
            dist = math.sqrt(du * du + dv * dv)

            # Frame border + concentric geometric rings + cross channels
            border = smoothstep(0.04, 0.09, min(min(u, 1.0 - u), min(v, 1.0 - v)))
            inner_frame = smoothstep(0.11, 0.14, min(min(u, 1.0 - u), min(v, 1.0 - v)))
            ring = 0.5 + 0.5 * math.cos(dist * 26.0)
            cross = smoothstep(0.03, 0.06, min(abs(du), abs(dv)))

            h = (1.0 - border) * 0.25 + border * (0.45 + 0.35 * (1.0 - inner_frame)) + inner_frame * (0.35 + 0.40 * ring * cross)
            h += (n_val - 0.5) * 0.14
            heights[y][x] = h

            # Terracotta + patinated bronze highlights
            gold = clamp01(0.45 + 0.55 * h)
            r = clamp01((0.68 * gold + 0.10 * (n_val - 0.5)))
            g = clamp01((0.36 * gold + 0.08 * (1.0 - h) + 0.06 * (n_val - 0.5)))
            b = clamp01((0.20 * gold + 0.14 * (1.0 - cross)))
            apx[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), 255)

    albedo.save(os.path.join(OUT_DIR, f"{prefix}_albedo.png"))
    height_to_normal_png(heights, size, 9.0, os.path.join(OUT_DIR, f"{prefix}_normal.png"))
    print(f"Generated {prefix}_albedo.png & {prefix}_normal.png ({size}x{size})")


def generate_bark_textures(prefix: str, size: int, seed: int):
    """Vertical ridged tree-bark albedo (sRGB) + deep furrow normal map (UNORM)."""
    grids = [make_value_noise_grid(n, seed + idx * 19) for idx, n in enumerate([8, 16, 32, 64])]
    albedo = Image.new("RGBA", (size, size))
    apx = albedo.load()
    heights = [[0.0] * size for _ in range(size)]

    for y in range(size):
        v = y / size
        for x in range(size):
            u = x / size
            warp = fbm_tile(grids, u * 1.5, v * 0.5) * 0.08
            ridge = 0.5 + 0.5 * math.sin((u + warp) * 14.0 * 2.0 * math.pi)
            fine = fbm_tile(grids, u * 3.0, v * 1.0)
            h = ridge * 0.65 + fine * 0.35
            heights[y][x] = h

            r = clamp01(0.24 + 0.22 * h)
            g = clamp01(0.16 + 0.15 * h)
            b = clamp01(0.10 + 0.09 * h)
            apx[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), 255)

    albedo.save(os.path.join(OUT_DIR, f"{prefix}_albedo.png"))
    height_to_normal_png(heights, size, 10.0, os.path.join(OUT_DIR, f"{prefix}_normal.png"))
    print(f"Generated {prefix}_albedo.png & {prefix}_normal.png ({size}x{size})")


def generate_foliage_textures(prefix: str, size: int, seed: int):
    """Layered lush pine/oak canopy albedo (sRGB) + leafy normal map (UNORM)."""
    grids = [make_value_noise_grid(n, seed + idx * 23) for idx, n in enumerate([8, 16, 32, 64])]
    albedo = Image.new("RGBA", (size, size))
    apx = albedo.load()
    heights = [[0.0] * size for _ in range(size)]

    for y in range(size):
        v = y / size
        for x in range(size):
            u = x / size
            n1 = fbm_tile(grids, u * 2.0, v * 2.0)
            n2 = fbm_tile(grids, u * 5.0 + 0.3, v * 5.0 + 0.7)
            leaf = 0.5 + 0.5 * math.sin((u * 12.0 + n1 * 2.5) * math.pi) * math.cos((v * 12.0 + n2 * 2.5) * math.pi)
            h = clamp01(0.45 * leaf + 0.35 * n1 + 0.20 * n2)
            heights[y][x] = h

            r = clamp01(0.12 + 0.16 * h)
            g = clamp01(0.30 + 0.34 * h)
            b = clamp01(0.10 + 0.12 * h)
            apx[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), 255)

    albedo.save(os.path.join(OUT_DIR, f"{prefix}_albedo.png"))
    height_to_normal_png(heights, size, 8.5, os.path.join(OUT_DIR, f"{prefix}_normal.png"))
    print(f"Generated {prefix}_albedo.png & {prefix}_normal.png ({size}x{size})")


def generate_forest_floor_textures(prefix: str, size: int, seed: int):
    """Mossy forest earth & clover ground albedo (sRGB) + organic soil normal map (UNORM)."""
    grids = [make_value_noise_grid(n, seed + idx * 29) for idx, n in enumerate([8, 16, 32, 64])]
    albedo = Image.new("RGBA", (size, size))
    apx = albedo.load()
    heights = [[0.0] * size for _ in range(size)]

    for y in range(size):
        v = y / size
        for x in range(size):
            u = x / size
            n1 = fbm_tile(grids, u, v)
            n2 = fbm_tile(grids, u * 3.0 + 0.2, v * 3.0 + 0.4)
            moss = smoothstep(0.35, 0.68, n1)
            h = clamp01(0.55 * n1 + 0.45 * n2)
            heights[y][x] = h

            # Blend dark loam earth with mossy meadow green
            earth_r, earth_g, earth_b = 0.26 + 0.10 * n2, 0.21 + 0.08 * n2, 0.14 + 0.05 * n2
            moss_r, moss_g, moss_b = 0.18 + 0.10 * n2, 0.34 + 0.16 * n2, 0.13 + 0.06 * n2
            r = clamp01(earth_r * (1.0 - moss) + moss_r * moss)
            g = clamp01(earth_g * (1.0 - moss) + moss_g * moss)
            b = clamp01(earth_b * (1.0 - moss) + moss_b * moss)
            apx[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), 255)

    albedo.save(os.path.join(OUT_DIR, f"{prefix}_albedo.png"))
    height_to_normal_png(heights, size, 7.5, os.path.join(OUT_DIR, f"{prefix}_normal.png"))
    print(f"Generated {prefix}_albedo.png & {prefix}_normal.png ({size}x{size})")


def generate_grass_blades_rgba(filename: str, size: int, seed: int):
    """
    Generates an RGBA alpha-tested grass tuft cutout texture (v=1 at roots, v=0 at tips).
    Background RGB is pre-bled with matching grass green so anisotropic/bilinear sampling
    around the `clip(a - 0.5)` threshold produces crisp edges with zero dark halos.
    """
    rng = random.Random(seed)
    blades = []
    for _ in range(28):
        bx = rng.uniform(0.08, 0.92)
        bh = rng.uniform(0.50, 0.94)
        bw = rng.uniform(0.022, 0.048)
        bend = rng.uniform(-0.18, 0.18)
        tint = rng.uniform(-0.08, 0.10)
        blades.append((bx, bh, bw, bend, tint))

    img = Image.new("RGBA", (size, size))
    px = img.load()

    for y in range(size):
        v = y / (size - 1)       # 0 = top, 1 = bottom root
        h_frac = 1.0 - v         # 0 at ground, 1 at top
        for x in range(size):
            u = x / (size - 1)
            hit = False
            best_shade = 0.0
            best_tint = 0.0

            for bx, bh, bw, bend, tint in blades:
                if h_frac > bh:
                    continue
                t = h_frac / bh  # 0 at root, 1 at blade tip
                cx = bx + bend * (t * t)
                half_w = bw * (1.0 - 0.88 * (t ** 1.25))
                dist = abs(u - cx)
                if dist <= half_w:
                    hit = True
                    # Brighter center rib + sunlit blade tips
                    rib = 1.0 - (dist / max(half_w, 1e-5)) * 0.35
                    shade = (0.45 + 0.55 * t) * rib
                    if shade > best_shade:
                        best_shade = shade
                        best_tint = tint

            # Pre-bled grass RGB even for transparent pixels (alpha = 0)
            if hit:
                r = clamp01(0.16 + 0.24 * best_shade + best_tint * 0.5)
                g = clamp01(0.32 + 0.46 * best_shade + best_tint)
                b = clamp01(0.09 + 0.14 * best_shade)
                alpha = 255
            else:
                r = clamp01(0.18 + 0.18 * h_frac)
                g = clamp01(0.36 + 0.32 * h_frac)
                b = clamp01(0.10 + 0.08 * h_frac)
                alpha = 0

            px[x, y] = (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5), alpha)

    out_path = os.path.join(OUT_DIR, filename)
    img.save(out_path)
    print(f"Generated {filename} ({size}x{size}, RGBA alpha-cutout)")


def generate_water_normal(filename: str, size: int, seed: int):
    """Seamless periodic multi-wave interference heightfield converted to DirectX water normal map."""
    grids = [make_value_noise_grid(n, seed + idx * 37) for idx, n in enumerate([8, 16, 32, 64])]
    heights = [[0.0] * size for _ in range(size)]
    for y in range(size):
        v = y / size
        for x in range(size):
            u = x / size
            # Periodic overlapping ripples (integer frequencies ensure 100% seamless tiling)
            w1 = math.sin((u * 3.0 + v * 2.0) * 2.0 * math.pi) * 0.28
            w2 = math.sin((u * -2.0 + v * 4.0) * 2.0 * math.pi + 1.1) * 0.22
            w3 = math.cos((u * 5.0 - v * 3.0) * 2.0 * math.pi + 0.5) * 0.14
            turb = (fbm_tile(grids, u * 2.0, v * 2.0) - 0.5) * 0.55
            heights[y][x] = w1 + w2 + w3 + turb
    height_to_normal_png(heights, size, 5.5, os.path.join(OUT_DIR, filename))
    print(f"Generated {filename} ({size}x{size}, linear UNORM water ripples)")


def generate_particle_glow(filename: str, size: int):
    """Soft radial Gaussian spark/ember glow texture with bright core & smooth zero-alpha perimeter."""
    img = Image.new("RGBA", (size, size))
    px = img.load()
    for y in range(size):
        ny = (y / (size - 1)) * 2.0 - 1.0
        for x in range(size):
            nx = (x / (size - 1)) * 2.0 - 1.0
            r = math.sqrt(nx * nx + ny * ny)
            core = math.exp(-r * r * 6.5)
            halo = math.exp(-r * r * 2.4) * 0.65
            edge_fade = smoothstep(1.0, 0.72, r)
            intensity = clamp01((core + halo) * edge_fade)
            val = int(clamp01(0.45 + 0.55 * core) * 255.0 + 0.5)
            alpha = int(intensity * 255.0 + 0.5)
            px[x, y] = (val, val, val, alpha)
    img.save(os.path.join(OUT_DIR, filename))
    print(f"Generated {filename} ({size}x{size}, radial additive glow)")


if __name__ == "__main__":
    # 1. Courtyard stone flagstones (2x2 large cut slabs)
    generate_stone_tiles(
        "courtyard_stone", 512, cols=4, rows=4, stagger=True,
        stone_rgb=(0.56, 0.55, 0.51), mortar_rgb=(0.24, 0.23, 0.21),
        bevel_w=0.055, groove_w=0.025, normal_strength=10.0, seed=101
    )
    # 2. Ruin masonry bricks (for pillars & walls)
    generate_stone_tiles(
        "ruin_brick", 512, cols=3, rows=6, stagger=True,
        stone_rgb=(0.66, 0.60, 0.51), mortar_rgb=(0.28, 0.25, 0.21),
        bevel_w=0.06, groove_w=0.03, normal_strength=11.0, seed=202
    )
    # 3. Carved relic relief (for hero cube & ornamental spheres)
    generate_relic_carved("relic_carved", 512, seed=303)
    # 4. Phase 6 vegetation & forest clearing textures
    generate_bark_textures("tree_bark", 512, seed=404)
    generate_foliage_textures("tree_foliage", 512, seed=505)
    generate_forest_floor_textures("forest_floor", 512, seed=606)
    generate_grass_blades_rgba("grass_blades_rgba.png", 512, seed=707)
    # 5. Phase 9 VFX textures (water normal + radial particle glow)
    generate_water_normal("water_normal.png", 512, seed=808)
    generate_particle_glow("particle_glow.png", 128)
