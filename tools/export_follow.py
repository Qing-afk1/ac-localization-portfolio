"""
帧驱动：从原版 md3 的 hands 顶点逐帧反解手的刚体变换（Kabsch），
把同样的变换套到我们的刀身上 —— 这样刀把全程跟着手动，不会和手套脱节。
"""
import bpy
import os
import struct
import numpy as np
from mathutils import Vector

BLEND = r"C:\Users\Administrator\Desktop\ds\ac-loc\blade\blade_lowpoly.blend"
ORIG_MD3 = r"C:\Users\Administrator\Desktop\ds\AC-中文版\packages\models\weapons\knife\tris_high.md3"
OUT_MD3 = r"C:\Users\Administrator\Desktop\ds\ac-loc\blade\out\blade_v2.md3"

TARGET_Z_SPAN = 918.0
TARGET_CENTER = (312.0, 961.0, -323.0)
TILT_DEG = 24.0
EXTRA_SWING = 0.0         # 0 = 刀完全由手驱动，刀把全程黏在手上

os.makedirs(os.path.dirname(OUT_MD3), exist_ok=True)


def parse_md3(path):
    d = open(path, "rb").read()
    flags, nframes, ntags, nsrf, nskin, ofs_fr, _, ofs_srf, _ = struct.unpack_from("<9i", d, 72)
    frames_blob = d[ofs_fr:ofs_fr + nframes * 56]
    surfaces = {}
    so = ofs_srf
    for _ in range(nsrf):
        sname = d[so + 4:so + 68].split(b"\0")[0].decode("latin-1")
        sf, snf, nsh, nv, nt, o_tri, o_sh, o_uv, o_v, msize = struct.unpack_from("<10i", d, so + 68)
        surfaces[sname] = {"blob": d[so:so + msize], "frames": snf, "nverts": nv, "ofs_v": o_v, "start": so}
        so += msize
    return d, frames_blob, nframes, surfaces


def surface_verts(d, surf):
    """返回 (frames, nverts, 3) 的顶点数组。"""
    out = np.zeros((surf["frames"], surf["nverts"], 3), dtype=np.float64)
    for f in range(surf["frames"]):
        base = surf["start"] + surf["ofs_v"] + f * surf["nverts"] * 8
        for k in range(surf["nverts"]):
            x, y, z, _ = struct.unpack_from("<4h", d, base + k * 8)
            out[f, k] = (x, y, z)
    return out


def kabsch(A, B):
    """求 R,t 使 R@A[i]+t ≈ B[i]。"""
    ca, cb = A.mean(axis=0), B.mean(axis=0)
    H = (A - ca).T @ (B - cb)
    U, S, Vt = np.linalg.svd(H)
    d = np.sign(np.linalg.det(Vt.T @ U.T))
    D = np.diag([1.0, 1.0, d])
    R = Vt.T @ D @ U.T
    t = cb - R @ ca
    return R, t


d_orig, frames_blob, nframes, surfs = parse_md3(ORIG_MD3)
hands = surface_verts(d_orig, surfs["hands"])
print("hands frames", hands.shape)

# 每帧相对第 0 帧的刚体变换
transforms = []
ref = hands[0]
for f in range(nframes):
    R, t = kabsch(ref, hands[f])
    transforms.append((R, t))
print("frame 0 变换应为单位:", np.allclose(transforms[0][0], np.eye(3), atol=1e-3))

# --- 载入模型并摆到原刀位置 ---
bpy.ops.wm.open_mainfile(filepath=BLEND)
ob = next(o for o in bpy.data.objects if o.type == "MESH")
me = ob.data
me.calc_loop_triangles()
mw = ob.matrix_world

pts = np.array([[*(mw @ v.co)] for v in me.vertices], dtype=np.float64)
center = pts.mean(axis=0)
p0 = pts - center
vals, vecs = np.linalg.eigh(np.cov(p0.T))
order = np.argsort(vals)[::-1]
long_ax, width_ax, thick_ax = (vecs[:, order[i]] / np.linalg.norm(vecs[:, order[i]]) for i in range(3))

if long_ax[2] > 0:
    long_ax = -long_ax
    width_ax = -width_ax
thick_ax = np.cross(width_ax, long_ax); thick_ax /= np.linalg.norm(thick_ax)
width_ax = np.cross(long_ax, thick_ax); width_ax /= np.linalg.norm(width_ax)

R0 = np.stack([thick_ax, width_ax, long_ax], axis=1)
new = p0 @ R0

th = np.radians(TILT_DEG)
rot = np.array([[1, 0, 0], [0, np.cos(th), -np.sin(th)], [0, np.sin(th), np.cos(th)]])
new = new @ rot.T

z_min, z_max = new[:, 2].min(), new[:, 2].max()
new *= TARGET_Z_SPAN / (z_max - z_min)
new[:, 0] += TARGET_CENTER[0] - (new[:, 0].min() + new[:, 0].max()) / 2
new[:, 1] += TARGET_CENTER[1] - (new[:, 1].min() + new[:, 1].max()) / 2
new[:, 2] += TARGET_CENTER[2] - (new[:, 2].min() + new[:, 2].max()) / 2
print("BASE_BBOX", [round(float(x), 1) for x in new.min(axis=0)], [round(float(x), 1) for x in new.max(axis=0)])

for i, v in enumerate(me.vertices):
    v.co = Vector((float(new[i][0]), float(new[i][1]), float(new[i][2])))

uv_layer = me.uv_layers.active
key, verts, uvs, tris = {}, [], [], []
for tri in me.loop_triangles:
    idx = []
    for li in tri.loops:
        uv = uv_layer.data[li].uv
        k = (me.loops[li].vertex_index, round(uv[0], 3), round(uv[1], 3))
        if k not in key:
            key[k] = len(verts)
            p = me.vertices[me.loops[li].vertex_index].co
            verts.append((p.x, p.y, p.z))
            uvs.append((uv[0], uv[1]))
        idx.append(key[k])
    tris.append((idx[0], idx[2], idx[1]))

verts = np.array(verts, dtype=np.float64)

# 刀柄顶点簇中心，用于叠加自主挥动
zmin, zmax = verts[:, 2].min(), verts[:, 2].max()
grip_sel = verts[:, 2] <= zmin + (zmax - zmin) * 0.08
PIVOT = verts[grip_sel].mean(axis=0)

EXTRA = {8: (26.0, 12.0), 9: (6.0, 2.0), 10: (-24.0, -14.0), 11: (-52.0, -26.0), 12: (-72.0, -34.0)}

def extra_rot(deg_x, deg_z):
    ax, az = np.radians(deg_x), np.radians(deg_z)
    Rx = np.array([[1, 0, 0], [0, np.cos(ax), -np.sin(ax)], [0, np.sin(ax), np.cos(ax)]])
    Rz = np.array([[np.cos(az), -np.sin(az), 0], [np.sin(az), np.cos(az), 0], [0, 0, 1]])
    return Rz @ Rx

chunks = []
for f in range(nframes):
    Rh, th_ = transforms[f]
    frame_v = (Rh @ verts.T).T + th_

    dx, dz = EXTRA.get(f, (0.0, 0.0))
    if f not in EXTRA:
        dz = 1.2 * np.sin(f / 3.0)
        dx = 0.8 * np.cos(f / 4.0)
    Re = extra_rot(dx * EXTRA_SWING, dz * EXTRA_SWING)
    frame_v = (Re @ (frame_v - PIVOT).T).T + PIVOT

    buf = []
    for q in frame_v:
        buf.append(struct.pack("<4h", int(round(q[0])), int(round(q[1])), int(round(q[2])), 0))
    chunks.append(b"".join(buf))

xyz = b"".join(chunks)
nverts, ntris = len(verts), len(tris)
print("EXPORT_VERTS", nverts, "TRIS", ntris)

SHADER = (b"models/players/model/skin.tga").ljust(64, b"\0")
shaders = SHADER + struct.pack("<i", 0)
st = b"".join(struct.pack("<2f", u, v) for (u, v) in uvs)
tri_blob = b"".join(struct.pack("<3i", a, b, c) for (a, b, c) in tris)

HDR = 108
ofs_shaders = HDR
ofs_st = ofs_shaders + len(shaders)
ofs_xyz = ofs_st + len(st)
ofs_tris = ofs_xyz + len(xyz)
mesh_size = ofs_tris + len(tri_blob)

surface = (b"IDP3" + b"weapon".ljust(64, b"\0")
           + struct.pack("<8i", 0, nframes, 1, nverts, ntris, ofs_tris, ofs_shaders, ofs_st)
           + struct.pack("<2i", ofs_xyz, mesh_size)
           + shaders + st + xyz + tri_blob)
assert len(surface) == mesh_size

data = (b"IDP3" + struct.pack("<i", 15) + b"blade_v2.md3".ljust(64, b"\0")
        + struct.pack("<9i", 0, nframes, 0, 2, 0, 108, 108 + len(frames_blob), 108 + len(frames_blob), 0)
        + frames_blob + surface + surfs["hands"]["blob"])
eof = len(data)
data = data[:104] + struct.pack("<i", eof) + data[108:]
open(OUT_MD3, "wb").write(data)
print("WROTE", OUT_MD3, len(data))