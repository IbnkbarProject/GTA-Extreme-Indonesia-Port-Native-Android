/* v1.0.4 (v54): bounds for what a DFF's stream says before RenderWare builds on it (bamatlst.c, bamesh.c, bageomet.c).
 * C99 and C++98, no RenderWare header: host-tested. Each check is where the material list, the BinMesh or the
 * triangles are built from the stream, so nothing later has to guess whether a pointer is good:
 *  - a material list entry refers back only to an entry already read (PC indexed any slot: an unfilled one, or past
 *    the list, and bumped a refCount through it);
 *  - a BinMesh names materials the list has, its meshes' index counts add up to the header's total before an index is
 *    written (PC wrote past its allocation when they did not), its sizes neither wrap 32 bits nor pass the chunk, and
 *    its vertex indices are the geometry's;
 *  - a triangle's vertices are the geometry's and its material is the list's or rpTRIANGLENOMATERIAL (0xFFFF).
 * A failed check rejects the geometry (the model's load fails, the streaming's broken-file rule takes it from there);
 * PortRwStreamReject reports it (streaming.cpp, rate-limited, with the model being converted). */
#ifndef PORT_RW_STREAM_VALIDATE_H
#define PORT_RW_STREAM_VALIDATE_H

/* static inline: no unused-function warning in a unit that calls only some of them (C99 and C++98 both have it) */
#define PORT_RW_FN static inline

#define PORT_RW_U32_MAX 0xFFFFFFFFu
#define PORT_RW_NOMATERIAL 0xFFFFu
/* a material index is 16 bits in a triangle and in the build mesh */
#define PORT_RW_MAX_MATERIALS 0xFFFF
/* RpMeshHeader's numMeshes is 16 bits */
#define PORT_RW_MAX_MESHES 0xFFFF

/* a * b + c in 32 bits; 0 when it wraps */
PORT_RW_FN int PortRwMulAdd(unsigned int a, unsigned int b, unsigned int c, unsigned int *out)
{
    unsigned int product;
    if (b != 0 && a > PORT_RW_U32_MAX / b)
        return 0;
    product = a * b;
    if (product > PORT_RW_U32_MAX - c)
        return 0;
    *out = product + c;
    return 1;
}

/* the material list's count: 0 < len <= 0xFFFF and its struct (count + one int32 each) fits the chunk */
PORT_RW_FN int PortRwMatListLenOk(int len, unsigned int structSize)
{
    unsigned int need;
    if (len <= 0 || len > PORT_RW_MAX_MATERIALS)
        return 0;
    if (!PortRwMulAdd((unsigned int)len, 4u, 4u, &need))
        return 0;
    return need <= structSize;
}

/* entry i of a material list: a new material (< 0) or one of the i read before it */
PORT_RW_FN int PortRwMatListRefOk(int ref, int i)
{
    return ref < 0 || ref < i;
}

/* the BinMesh header: numMeshes fits RpMeshHeader's 16 bits, and with every index (non-native only) the chunk holds
 * it: 12 bytes of header, 8 per mesh, 4 per index */
PORT_RW_FN int PortRwBinMeshFitsChunk(unsigned int numMeshes, unsigned int totalIndices, int hasIndices,
                                  unsigned int chunkLength)
{
    unsigned int need;
    if (numMeshes > PORT_RW_MAX_MESHES)
        return 0;
    if (!PortRwMulAdd(numMeshes, 8u, 12u, &need))
        return 0;
    if (hasIndices)
    {
        unsigned int indices;
        if (!PortRwMulAdd(totalIndices, 4u, 0u, &indices) || need > PORT_RW_U32_MAX - indices)
            return 0;
        need += indices;
    }
    return need <= chunkLength;
}

/* the mesh header's allocation: header + (mesh + 4) per mesh + one index each (non-native), without wrapping */
PORT_RW_FN int PortRwMeshAllocSize(unsigned int headerSize, unsigned int meshSize, unsigned int indexSize,
                               unsigned int numMeshes, unsigned int totalIndices, int hasIndices, unsigned int *size)
{
    unsigned int s;
    if (!PortRwMulAdd(numMeshes, meshSize + 4u, headerSize, &s))
        return 0;
    if (hasIndices)
    {
        unsigned int indices;
        if (!PortRwMulAdd(totalIndices, indexSize, 0u, &indices) || s > PORT_RW_U32_MAX - indices)
            return 0;
        s += indices;
    }
    *size = s;
    return 1;
}

/* one mesh of a BinMesh: its material is the list's, and its indices still fit the header's total */
PORT_RW_FN int PortRwMeshEntryOk(int matIndex, int numMaterials, unsigned int numIndices, unsigned int sumBefore,
                             unsigned int totalIndices)
{
    if (matIndex < 0 || matIndex >= numMaterials)
        return 0;
    if (sumBefore > totalIndices)
        return 0;
    return numIndices <= totalIndices - sumBefore;
}

/* a vertex index of a mesh or a triangle */
PORT_RW_FN int PortRwVertexOk(unsigned int vertex, int numVertices)
{
    return numVertices > 0 && vertex < (unsigned int)numVertices;
}

/* a triangle's material: the list's, or none */
PORT_RW_FN int PortRwTriangleMaterialOk(unsigned int matIndex, int numMaterials)
{
    return matIndex == PORT_RW_NOMATERIAL || (numMaterials > 0 && matIndex < (unsigned int)numMaterials);
}

/* a triangle the rebuild (RpGeometryUnlock) may add: a material of the list (never NOMATERIAL, which has none to
 * index) and the geometry's vertices */
PORT_RW_FN int PortRwRebuildTriangleOk(unsigned int v0, unsigned int v1, unsigned int v2, unsigned int matIndex,
                                   int numVertices, int numMaterials)
{
    if (matIndex == PORT_RW_NOMATERIAL || numMaterials <= 0 || matIndex >= (unsigned int)numMaterials)
        return 0;
    return PortRwVertexOk(v0, numVertices) && PortRwVertexOk(v1, numVertices) && PortRwVertexOk(v2, numVertices);
}

/* the geometry's struct chunk holds what its header says follows it: the header (with the old streams' surface
 * properties), for a non-native geometry with vertices its prelight, texture coordinates and triangles, and one
 * morph target header each (their points and normals are read into buffers sized from numVerts). Counts are not
 * negative, the texture coordinate sets fit the geometry's array (maxSets), and nothing wraps 32 bits */
PORT_RW_FN int PortRwGeometryStructFits(int numVerts, int numTris, int numMorph, unsigned int texSets,
                                         unsigned int maxSets, int prelit, int native, unsigned int headerSize,
                                         unsigned int morphSize, unsigned int structSize)
{
    unsigned int need = headerSize, part;
    if (numVerts < 0 || numTris < 0 || numMorph < 0 || texSets > maxSets)
        return 0;
    if (!native && numVerts > 0)
    {
        if (prelit)
        {
            if (!PortRwMulAdd((unsigned int)numVerts, 4u, need, &need))
                return 0;
        }
        if (!PortRwMulAdd((unsigned int)numVerts, 8u, 0u, &part) || !PortRwMulAdd(part, texSets, need, &need))
            return 0;
        if (!PortRwMulAdd((unsigned int)numTris, 8u, need, &need))
            return 0;
    }
    if (!PortRwMulAdd((unsigned int)numMorph, morphSize, need, &need))
        return 0;
    return need <= structSize;
}

/* reasons, for PortRwStreamReject */
enum PortRwReject
{
    PORT_RW_REJECT_MATLIST_LEN = 1,
    PORT_RW_REJECT_MATLIST_REF,
    PORT_RW_REJECT_MATLIST_ALLOC,
    PORT_RW_REJECT_MESH_HEADER,
    PORT_RW_REJECT_MESH_SIZE,
    PORT_RW_REJECT_MESH_ENTRY,
    PORT_RW_REJECT_MESH_VERTEX,
    PORT_RW_REJECT_MESH_TOTAL,
    PORT_RW_REJECT_TRIANGLE,
    PORT_RW_REJECT_MATLIST_MISSING,
    PORT_RW_REJECT_REBUILD_SKIPPED,
    PORT_RW_REJECT_REBUILD_ALLOC,
    PORT_RW_REJECT_GEOMETRY_STRUCT,
    /* not a rejection: telemetry (FIX 4's BinMesh question) */
    PORT_RW_NOTE_LOCK_DROPS_MESH,
    PORT_RW_NOTE_REBUILD,
    PORT_RW_REJECT_COUNT
};

PORT_RW_FN const char *PortRwRejectName(int why)
{
    switch (why)
    {
    case PORT_RW_REJECT_MATLIST_LEN: return "material list count does not fit its chunk";
    case PORT_RW_REJECT_MATLIST_REF: return "material list entry refers to an entry not read yet";
    case PORT_RW_REJECT_MATLIST_ALLOC: return "material list allocation failed";
    case PORT_RW_REJECT_MESH_HEADER: return "BinMesh header does not fit its chunk";
    case PORT_RW_REJECT_MESH_SIZE: return "BinMesh size wraps 32 bits";
    case PORT_RW_REJECT_MESH_ENTRY: return "BinMesh mesh names a missing material or passes the index total";
    case PORT_RW_REJECT_MESH_VERTEX: return "BinMesh index past the geometry's vertices";
    case PORT_RW_REJECT_MESH_TOTAL: return "BinMesh meshes do not add up to the index total";
    case PORT_RW_REJECT_TRIANGLE: return "triangle vertex or material out of range";
    case PORT_RW_REJECT_MATLIST_MISSING: return "geometry has no material list";
    case PORT_RW_REJECT_REBUILD_SKIPPED: return "mesh rebuild left out triangles without a usable material";
    case PORT_RW_REJECT_REBUILD_ALLOC: return "mesh rebuild allocation failed";
    case PORT_RW_REJECT_GEOMETRY_STRUCT: return "geometry header's counts do not fit its chunk";
    case PORT_RW_NOTE_LOCK_DROPS_MESH: return "(note) a polygon lock dropped a geometry's BinMesh";
    case PORT_RW_NOTE_REBUILD: return "(note) mesh rebuilt from triangles";
    default: return "?";
    }
}

#ifdef __cplusplus
extern "C" {
#endif
/* streaming.cpp (the Android build): the rejection, with a, b, c its numbers; the host tests give their own */
void PortRwStreamReject(int why, long a, long b, long c);
#ifdef __cplusplus
}
#endif

#endif
