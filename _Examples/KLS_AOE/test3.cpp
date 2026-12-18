#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_StaticSpatialIndex.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Terrain.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Persistence.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RNG.h>

#include <filesystem>
#include <chrono>

namespace KLS_AOE_Test
{
    static std::shared_ptr<KLS::KLS_BVH> g_test_bvh = nullptr;

    void RunTest3(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Foundation Test 3 (Static BVH) ---");

        const int object_count = 50000;
        KLS_INFO("Building BVH with {0} objects...", object_count);

        std::vector<KLS::KLS_BVHPrimitive> primitives;
        primitives.reserve(object_count);

        KLS::KLS_GenRNG rng(9999, 1234);
        for (int i = 0; i < object_count; ++i)
        {
            float x = (rng.NextFloat() - 0.5f) * 500.0f; // -250m to +250m
            float z = (rng.NextFloat() - 0.5f) * 500.0f;

            KLS::KLS_BVHPrimitive prim;
            prim.m_entity = KLS::KLS_EntityHandle(static_cast<uint32_t>(i), 1);

            // Each object is a 2m cube
            prim.m_bounds.m_min = KLS::KLS_WorldPos(
                static_cast<int64_t>((x - 1.0f) * KLS::COORD_SCALE), 0,
                static_cast<int64_t>((z - 1.0f) * KLS::COORD_SCALE)
            );
            prim.m_bounds.m_max = KLS::KLS_WorldPos(
                static_cast<int64_t>((x + 1.0f) * KLS::COORD_SCALE), 2000000,
                static_cast<int64_t>((z + 1.0f) * KLS::COORD_SCALE)
            );
            primitives.push_back(prim);
        }

        auto start_time = std::chrono::high_resolution_clock::now();

        g_test_bvh = KLS::KLS_BVH::Build(primitives);

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();

        KLS_INFO("BVH built in {0} us with {1} nodes.", duration, g_test_bvh->GetNodeCount());

        const int query_count = 10000;
        std::vector<KLS::KLS_EntityHandle> results;
        uint64_t total_results = 0;

        KLS::KLS_GenRNG query_rng(8888, 4321);

        start_time = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < query_count; ++i)
        {
            float qx = (query_rng.NextFloat() - 0.5f) * 500.0f;
            float qz = (query_rng.NextFloat() - 0.5f) * 500.0f;

            KLS::KLS_AABB query;
            query.m_min = KLS::KLS_WorldPos(
                static_cast<int64_t>((qx - 10.0f) * KLS::COORD_SCALE), 0,
                static_cast<int64_t>((qz - 10.0f) * KLS::COORD_SCALE)
            );
            query.m_max = KLS::KLS_WorldPos(
                static_cast<int64_t>((qx + 10.0f) * KLS::COORD_SCALE), 2000000,
                static_cast<int64_t>((qz + 10.0f) * KLS::COORD_SCALE)
            );

            g_test_bvh->QueryAABB(query, results);
            total_results += results.size();
        }
        end_time = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();

        KLS_INFO("{0} queries executed in {1} us. Average: {2} us/query. Total results: {3}",
            query_count, duration, static_cast<double>(duration) / query_count, total_results);

        KLS_INFO("--- Finished KLS_AOE Foundation Test 3 ---");
    }

    void CleanupTest3(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Cleaning up KLS_AOE Foundation Test 3 ---");
        g_test_bvh.reset();
    }
}