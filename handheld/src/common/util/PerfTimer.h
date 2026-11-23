#pragma once
//Recreated
#include "Core/Debug/Log.h"




#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <iostream>

struct ChunkPerfMetrics {
    std::atomic<uint64_t> dbHasKeyCalls{0};
    std::atomic<uint64_t> dbReadCalls{0};
    std::atomic<uint64_t> dbChunkReadHits{0};
    std::atomic<uint64_t> dbUs{0};
    std::atomic<uint64_t> chunkNewCalls{0};
    std::atomic<uint64_t> chunkDeleteCalls{0};
    std::atomic<uint64_t> subChunkNewCalls{0};
    std::atomic<uint64_t> subChunkDeleteCalls{0};
    std::atomic<uint64_t> poolMallocCalls{0};
    std::atomic<uint64_t> poolFreeCalls{0};
    std::atomic<uint64_t> lightPropagateCalls{0};
    std::atomic<uint64_t> lightUs{0};
    std::atomic<uint64_t> meshRebuilds{0};
    std::atomic<uint64_t> emptySubChunksSkipped{0};
    std::atomic<uint64_t> meshUs{0};
    std::atomic<uint64_t> faceSorts{0};
    std::atomic<uint64_t> faceSortUs{0};
    std::atomic<uint64_t> unloadUs{0};
    std::atomic<uint64_t> loadPhaseUs{0};
    std::atomic<uint64_t> renderUs{0};
    std::atomic<uint64_t> frameUs{0};
    std::atomic<uint64_t> meshBuildUs{0};   // RenderChunk::rebuild (block sorting + tessellation)
    std::atomic<uint64_t> meshUploadUs{0};  // RenderChunk::endRebuild (face lists + GL upload)
    alignas(64) uint64_t drawCalls = 0;
    uint64_t drawnVertices = 0;
    uint64_t drawnTriangles = 0;

    void reset() {
        meshBuildUs.store(0, std::memory_order_relaxed);
        meshUploadUs.store(0, std::memory_order_relaxed);
        drawCalls = 0;
        drawnVertices = 0;
        drawnTriangles = 0;
        dbHasKeyCalls.store(0, std::memory_order_relaxed);
        dbReadCalls.store(0, std::memory_order_relaxed);
        dbChunkReadHits.store(0, std::memory_order_relaxed);
        dbUs.store(0, std::memory_order_relaxed);
        chunkNewCalls.store(0, std::memory_order_relaxed);
        chunkDeleteCalls.store(0, std::memory_order_relaxed);
        subChunkNewCalls.store(0, std::memory_order_relaxed);
        subChunkDeleteCalls.store(0, std::memory_order_relaxed);
        poolMallocCalls.store(0, std::memory_order_relaxed);
        poolFreeCalls.store(0, std::memory_order_relaxed);
        lightPropagateCalls.store(0, std::memory_order_relaxed);
        lightUs.store(0, std::memory_order_relaxed);
        meshRebuilds.store(0, std::memory_order_relaxed);
        emptySubChunksSkipped.store(0, std::memory_order_relaxed);
        meshUs.store(0, std::memory_order_relaxed);
        faceSorts.store(0, std::memory_order_relaxed);
        faceSortUs.store(0, std::memory_order_relaxed);
        unloadUs.store(0, std::memory_order_relaxed);
        loadPhaseUs.store(0, std::memory_order_relaxed);
        renderUs.store(0, std::memory_order_relaxed);
        frameUs.store(0, std::memory_order_relaxed);
    }

    static ChunkPerfMetrics instance;
};

class ScopedProfilee
{
public:
    static std::mutex profilemutex;
    ScopedProfilee(const char* name)
        : m_name(name),
        m_start(std::chrono::high_resolution_clock::now())
    {
        std::lock_guard lg(profilemutex);
        activeProfiles.push_back(0);

    }

    ~ScopedProfilee()
    {
        std::lock_guard lg(profilemutex);
        auto end = std::chrono::high_resolution_clock::now();

        double ms = std::chrono::duration<double, std::milli>(
            end - m_start
        ).count();

        double exclusive = ms - activeProfiles.back();

        auto& total = timings[m_name];
        total.inclusiveTime += ms;
        total.exclusiveTime += exclusive;
        total.calls++;

        if (ms > 10.0)
        {
            LOGW("[PROFILE] %s took %.2f ms\n", m_name.c_str(), ms);
        }

        activeProfiles.pop_back();

        if (!activeProfiles.empty())
        {
            activeProfiles.back() += ms;//this is fine since remember, ms is inclusive time
        }
    }

    struct Timing
    {
        double inclusiveTime = 0;
        double exclusiveTime = 0;
        uint64_t calls = 0;
    };

    static void beginreport()
    {
        std::lock_guard lg(profilemutex);
        for (auto& t : timings)
        {
            t.second.calls = 0;
            t.second.inclusiveTime = 0;
            t.second.exclusiveTime = 0;
        }
        startReport = std::chrono::high_resolution_clock::now();
    }

    static void report()
    {
        std::lock_guard lg(profilemutex);
        std::vector<std::pair<std::string,Timing>> sorted;

        auto endReport = std::chrono::high_resolution_clock::now();

        double ms = std::chrono::duration<double, std::milli>(
            endReport - startReport
        ).count();


        for (auto& t : timings)
        {
            sorted.push_back(t);
            t.second.calls = 0;
            t.second.inclusiveTime = 0;
            t.second.exclusiveTime = 0;
        }

        std::sort(sorted.begin(), sorted.end(), [](std::pair<std::string, Timing>& a, std::pair<std::string, Timing>& b)
            {
                return a.second.exclusiveTime > b.second.exclusiveTime;
            });

        for (auto& t : sorted)
        {
            printf("[PROFILE] Task %s had %i calls and took %f/%.2f seconds inclusive, %f/%.2f seconds exclusive\n",t.first.c_str(), (int)t.second.calls, t.second.inclusiveTime / 1000.0, ms / 1000.0, t.second.exclusiveTime / 1000.0, ms / 1000.0);
        }
    }
    
    static std::chrono::high_resolution_clock::time_point startReport;
    static std::unordered_map<std::string, Timing> timings;
    static std::vector<double> activeProfiles;

private:
    std::string m_name;
    std::chrono::high_resolution_clock::time_point m_start;
};


#ifdef ENABLE_SCOPED_PROFILE
#define ScopedProfile(name) ScopedProfilee profiler___(name)
#else
#define ScopedProfile(name) ((void)0)
#endif