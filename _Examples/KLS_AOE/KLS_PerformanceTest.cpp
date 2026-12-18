#include "tests.h"

#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECS.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>

#include <KLS_Core/KLS_Map2D/_Include/KLS_WorldTypes.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Grid.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_SpatialIndex.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_RNG.h>

#include <chrono>
#include <vector>
#include <iostream>

namespace KLS_AOE_Test
{
    void RunTest_Performance(KLS::core::KLS_Level* level)
    {
        KLS_INFO("--- Starting KLS_AOE Phase 12: Performance Benchmarks ---");

        // 1. Setup
        KLS::KLS_Grid dynamic_grid(1, KLS::DYNAMIC_GRID_CELL_SIZE_UNITS, KLS::DYNAMIC_GRID_CELL_SIZE_UNITS);
        KLS::KLS_DynamicSpatialIndex spatial_index(dynamic_grid, 250, 250, -125, -125);

        const int NUM_ENTITIES = 25000;
        const int NUM_QUERIES = 10000;

        KLS::KLS_GenRNG rng(12345, 999);

        // Pre-generate random positions and bounds
        std::vector<KLS::KLS_EntityHandle> entities;
        std::vector<KLS::KLS_AABB> bounds;
        entities.reserve(NUM_ENTITIES);
        bounds.reserve(NUM_ENTITIES);

        for (int i = 0; i < NUM_ENTITIES; ++i)
        {
            float x = (rng.NextFloat() - 0.5f) * 1000.0f; // -500m to +500m
            float z = (rng.NextFloat() - 0.5f) * 1000.0f;

            KLS::KLS_AABB b;
            b.m_min = KLS::KLS_WorldPos(
                static_cast<int64_t>((x - 1.0f) * KLS::COORD_SCALE), 0,
                static_cast<int64_t>((z - 1.0f) * KLS::COORD_SCALE)
            );
            b.m_max = KLS::KLS_WorldPos(
                static_cast<int64_t>((x + 1.0f) * KLS::COORD_SCALE), 2000000,
                static_cast<int64_t>((z + 1.0f) * KLS::COORD_SCALE)
            );

            entities.push_back(KLS::KLS_EntityHandle(i, 1));
            bounds.push_back(b);
        }

        // Benchmark 1: Inserts
        auto start_time = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < NUM_ENTITIES; ++i)
        {
            spatial_index.Insert(entities[i], bounds[i]);
        }
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration_us = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();
        KLS_INFO("Insert {0} entities: {1} us (Target: < 5.0 ms)", NUM_ENTITIES, duration_us / 1000.0f);

        // Benchmark 2: Moving Updates (simulate a tick where 10% move)
        int num_moving = NUM_ENTITIES / 10;
        std::vector<KLS::KLS_AABB> new_bounds = bounds;
        for (int i = 0; i < num_moving; ++i)
        {
            int idx = rng.NextUInt32() % NUM_ENTITIES;
            int64_t dx = (rng.NextUInt32() % 200000) - 100000;
            int64_t dz = (rng.NextUInt32() % 200000) - 100000;

            new_bounds[idx].m_min.m_x += dx;
            new_bounds[idx].m_min.m_z += dz;
            new_bounds[idx].m_max.m_x += dx;
            new_bounds[idx].m_max.m_z += dz;
        }

        start_time = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < num_moving; ++i)
        {
            spatial_index.Update(entities[i], new_bounds[i]);
        }
        end_time = std::chrono::high_resolution_clock::now();
        duration_us = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();
        KLS_INFO("Update {0} entities: {1} us (Target: < 1.0 ms)", num_moving, duration_us);

        // Benchmark 3: Spatial Queries
        std::vector<KLS::KLS_EntityHandle> results;
        uint64_t total_results = 0;

        start_time = std::chrono::high_resolution_clock::now();
        for (int i = 0; i < NUM_QUERIES; ++i)
        {
            float qx = (rng.NextFloat() - 0.5f) * 1000.0f;
            float qz = (rng.NextFloat() - 0.5f) * 1000.0f;

            KLS::KLS_AABB q;
            q.m_min = KLS::KLS_WorldPos(
                static_cast<int64_t>((qx - 10.0f) * KLS::COORD_SCALE), 0,
                static_cast<int64_t>((qz - 10.0f) * KLS::COORD_SCALE)
            );
            q.m_max = KLS::KLS_WorldPos(
                static_cast<int64_t>((qx + 10.0f) * KLS::COORD_SCALE), 2000000,
                static_cast<int64_t>((qz + 10.0f) * KLS::COORD_SCALE)
            );

            spatial_index.QueryAABB(q, results);
            total_results += results.size();
        }
        end_time = std::chrono::high_resolution_clock::now();
        duration_us = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();
        KLS_INFO("{0} Spatial Queries: {1} us (Target: < 1.0 ms). Total candidates: {2}",
            NUM_QUERIES, duration_us, total_results);

        KLS_INFO("--- Finished Performance Benchmarks ---");
    }

    void CleanupTest_Performance(KLS::core::KLS_Level* level) {}
}