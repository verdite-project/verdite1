"""A helmet modelled outside these tools, as an OBJ file in helmets/: builder space (body.py) from the
head's pivot, Y up, front +Z, its materials named metal, dark and player_colour."""
import os
import numpy as np

FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'helmets')

def read_obj(path):
    """The file's positions, normals and faces: (corner vertex ids, corner normal ids, material),
    ids from 0, a quad's corners in ring order as the file lists them."""
    positions, normals, faces, material = [], [], [], None
    with open(path) as f:
        for line in f:
            words = line.split()
            if not words:
                continue
            if words[0] == 'v':
                positions.append(np.array([float(x) for x in words[1:4]]))
            elif words[0] == 'vn':
                normals.append(np.array([float(x) for x in words[1:4]]))
            elif words[0] == 'usemtl':
                material = words[1]
            elif words[0] == 'f':
                corners = [w.split('/') for w in words[1:]]
                if len(corners) not in (3, 4):
                    raise ValueError(f'{path}: a face of {len(corners)} corners; triangles and quads only')
                if any(len(c) < 3 or not c[2] for c in corners):
                    raise ValueError(f'{path}: a face without normals')
                faces.append(([int(c[0]) - 1 for c in corners], [int(c[2]) - 1 for c in corners], material))
    return positions, normals, faces

def add_obj(part, name, materials):
    """The file helmets/NAME.obj's faces on part, at the part's pivot. materials maps the file's
    material names to the part's. Faces turn outward as the file's normals say; faces meeting on a
    corner with the same normal shade smoothly together, as they did where they were made."""
    positions, normals, faces = read_obj(os.path.join(FOLDER, name + '.obj'))
    ids = {}
    def vert(i):
        if i not in ids:
            ids[i] = part.vert(positions[i] + part.pivot)
        return ids[i]
    # Smoothing groups: faces sharing a corner (a vertex with the same normal) join one.
    parent = list(range(len(faces)))
    def root(f):
        while parent[f] != f:
            parent[f] = parent[parent[f]]
            f = parent[f]
        return f
    first_at = {}
    for f, (vs, ns, _) in enumerate(faces):
        for corner in zip(vs, ns):
            if corner in first_at:
                parent[root(f)] = root(first_at[corner])
            else:
                first_at[corner] = f
    groups = {}
    for f, (vs, ns, mat) in enumerate(faces):
        if mat not in materials:
            raise ValueError(f'{name}.obj: material {mat!r} is not one of {sorted(materials)}')
        strip = vs if len(vs) == 3 else [vs[0], vs[1], vs[3], vs[2]]   # the TMD's quads are strips
        P = [positions[i] for i in strip]
        facing = np.cross(P[1] - P[0], P[2] - P[0])
        if np.linalg.norm(facing) < 1e-6:
            continue
        if np.dot(facing, sum(normals[n] for n in ns)) < 0:
            strip = [strip[1], strip[0], strip[3], strip[2]] if len(strip) == 4 else [strip[0], strip[2], strip[1]]
        if root(f) not in groups:
            groups[root(f)] = part.group()
        part.faces.append(([vert(i) for i in strip], materials[mat], groups[root(f)]))
