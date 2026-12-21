// REG-017 CREATE_CAR and MatFX (the RW stream validation behind it). Production header: rw_stream_validate.h.
#include "harness.h"
#include "rw_stream_validate.h"

int main()
{
    CASE("multiply-add never wraps 32 bits", "REG-017");
    {
        unsigned int out = 0;
        CHECK(PortRwMulAdd(10u, 4u, 4u, &out) && out == 44u);
        CHECK(!PortRwMulAdd(0x40000000u, 4u, 0u, &out));
        CHECK(!PortRwMulAdd(0xFFFFFFFFu, 1u, 1u, &out));
        CHECK(PortRwMulAdd(0u, 0u, 7u, &out) && out == 7u);
    }

    CASE("material list count and references", "REG-017");
    {
        CHECK(PortRwMatListLenOk(3, 16u));
        CHECK(!PortRwMatListLenOk(3, 15u));
        CHECK(!PortRwMatListLenOk(0, 100u));
        CHECK(!PortRwMatListLenOk(0x10000, 0xFFFFFFFFu));
        CHECK(PortRwMatListRefOk(-1, 0));
        CHECK(PortRwMatListRefOk(0, 1));
        CHECK(!PortRwMatListRefOk(1, 1));
    }

    CASE("BinMesh header fits its chunk", "REG-017");
    {
        CHECK(PortRwBinMeshFitsChunk(2u, 6u, 1, 12u + 16u + 24u));
        CHECK(!PortRwBinMeshFitsChunk(2u, 6u, 1, 12u + 16u + 23u));
        CHECK(PortRwBinMeshFitsChunk(2u, 6u, 0, 12u + 16u));
        CHECK(!PortRwBinMeshFitsChunk(0x10000u, 0u, 0, 0xFFFFFFFFu));
        CHECK(!PortRwBinMeshFitsChunk(1u, 0x40000000u, 1, 0xFFFFFFFFu));
    }

    CASE("mesh entries: material in the list, indices within the total", "REG-017");
    {
        CHECK(PortRwMeshEntryOk(0, 2, 3u, 0u, 6u));
        CHECK(!PortRwMeshEntryOk(2, 2, 3u, 0u, 6u));
        CHECK(!PortRwMeshEntryOk(-1, 2, 3u, 0u, 6u));
        CHECK(!PortRwMeshEntryOk(0, 2, 4u, 3u, 6u));
        CHECK(!PortRwMeshEntryOk(0, 2, 0u, 7u, 6u));
    }

    CASE("rebuild never indexes NOMATERIAL (bageomet.c:468)", "REG-017");
    {
        CHECK(!PortRwRebuildTriangleOk(0, 1, 2, PORT_RW_NOMATERIAL, 3, 1));
        CHECK(PortRwRebuildTriangleOk(0, 1, 2, 0, 3, 1));
        CHECK(!PortRwRebuildTriangleOk(0, 1, 3, 0, 3, 1));
        CHECK(PortRwTriangleMaterialOk(PORT_RW_NOMATERIAL, 0));
        CHECK(!PortRwTriangleMaterialOk(1, 1));
        CHECK(!PortRwVertexOk(0, 0));
    }

    return gtaind_test::Finish("rw_stream_validate");
}
