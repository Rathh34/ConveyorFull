#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <string>
#include <vector>

#include "ConveyorCore/Simulation.h"

using namespace ConveyorCore;

namespace
{
constexpr int MeasuredTicks = 10000;
constexpr int Repetitions = 5;
constexpr int SegmentLength = 50;
constexpr int BranchLength = 25;

struct Flow
{
    const char* Name;
    std::int32_t SourcePeriod;
    /* Sinks stopped, the line fills up and nothing moves any more */
    bool bBlocked;
};

/* Low leaves most segments empty, medium puts a few items on each, sustained packs the line as tight as it gets */
constexpr Flow Flows[] = {
    {"low", 200, false},
    {"medium", 20, false},
    {"sustained", 1, false},
    {"blocked", 1, true},
};

struct Line
{
    Network Net;
    NodeIndex SinkA = InvalidIndex;
    NodeIndex SinkB = InvalidIndex;
};

/* Source -> 50 cell segments -> Splitter -> two 25 cell branches, each into a sink. Cells counts every cell of the network */
Line MakeLine(int Cells, std::int32_t SourcePeriod)
{
    Line Built;
    Network& Net = Built.Net;
    NodeIndex Previous = Net.AddSource(SourcePeriod);

    int TrunkLeft = Cells - 1 - 2 * BranchLength;
    while (TrunkLeft > 0)
    {
        const NodeIndex Belt = Net.AddSegment(std::min(TrunkLeft, SegmentLength));
        Net.Link(Previous, 0, Belt, 0);
        Previous = Belt;
        TrunkLeft -= SegmentLength;
    }

    const NodeIndex Split = Net.AddSplitter();
    Net.Link(Previous, 0, Split, 0);
    const NodeIndex BranchA = Net.AddSegment(BranchLength);
    const NodeIndex BranchB = Net.AddSegment(BranchLength);
    Built.SinkA = Net.AddSink();
    Built.SinkB = Net.AddSink();
    Net.Link(Split, 0, BranchA, 0);
    Net.Link(Split, 1, BranchB, 0);
    Net.Link(BranchA, 0, Built.SinkA, 0);
    Net.Link(BranchB, 0, Built.SinkB, 0);
    return Built;
}

struct Measure
{
    double MeanMicros = 0.0;
    double P95Micros = 0.0;
    double VisitedMean = 0.0;
    std::uint64_t FinalHash = 0;
};

Measure RunOnce(int Cells, const Flow& Current, TickMode Mode)
{
    const Line Built = MakeLine(Cells, Current.SourcePeriod);
    Simulation Sim(Built.Net);
    Sim.SetMode(Mode);
    if (Current.bBlocked)
    {
        Sim.SetRunning(Built.SinkA, false);
        Sim.SetRunning(Built.SinkB, false);
    }

    // Long enough for the first item to cross the whole line, and for a blocked line to fill up
    const int WarmUpTicks = 3 * Cells + 1000;
    for (int i = 0; i < WarmUpTicks; ++i)
    {
        Sim.Tick();
    }

    std::vector<double> Micros(MeasuredTicks);
    std::uint64_t Visited = 0;
    for (int i = 0; i < MeasuredTicks; ++i)
    {
        const auto Start = std::chrono::steady_clock::now();
        Sim.Tick();
        Micros[i] = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count();
        Visited += Sim.CellsVisited();
    }

    Measure Out;
    Out.MeanMicros = std::accumulate(Micros.begin(), Micros.end(), 0.0) / MeasuredTicks;
    Out.VisitedMean = static_cast<double>(Visited) / MeasuredTicks;

    std::sort(Micros.begin(), Micros.end());
    Out.P95Micros = Micros[MeasuredTicks * 95 / 100];
    Out.FinalHash = Sim.StateHash();
    return Out;
}

void WriteHeader(std::ofstream& Out, const char* What)
{
    Out << "# ConveyorCore " << Version << ", " << What << "\n";
#if defined(_MSC_VER)
    Out << "# compiler MSVC " << _MSC_VER;
#else
    Out << "# compiler " << __VERSION__;
#endif
#if defined(NDEBUG)
    Out << ", optimised build\n";
#else
    Out << ", debug build\n";
#endif
}

/* Tick cost of both versions on lines of growing size. False if the two versions end in different states */
bool WriteTickBench(const std::string& Path)
{
    std::ofstream Out(Path);
    WriteHeader(Out, "cost of one tick");
    Out << "# warm-up 3 * cells + 1000 ticks, then " << MeasuredTicks << " measured ticks, " << Repetitions << " repetitions\n";
    Out << "version,cells,flow,rep,mean_us,p95_us,visited_mean\n";
    Out << std::fixed << std::setprecision(3);

    bool bSameState = true;
    for (const int Cells : {100, 1000, 10000})
    {
        for (const Flow& Current : Flows)
        {
            for (int Rep = 0; Rep < Repetitions; ++Rep)
            {
                const Measure Full = RunOnce(Cells, Current, TickMode::Full);
                const Measure Active = RunOnce(Cells, Current, TickMode::Active);
                bSameState = bSameState && Full.FinalHash == Active.FinalHash;

                Out << "full," << Cells << ',' << Current.Name << ',' << Rep << ',' << Full.MeanMicros << ',' << Full.P95Micros << ',' << Full.VisitedMean << "\n";
                Out << "active," << Cells << ',' << Current.Name << ',' << Rep << ',' << Active.MeanMicros << ',' << Active.P95Micros << ',' << Active.VisitedMean << "\n";
            }
            std::printf("%5d cells, %s done\n", Cells, Current.Name);
        }
    }
    return bSameState;
}

/* Share of the output each merger input gets when both always have an item waiting */
void WriteMergerShare(const std::string& Path)
{
    std::ofstream Out(Path);
    WriteHeader(Out, "weighted merger throughput share");
    Out << "# two sources at one item per tick, 5 cell belts into the merger, " << MeasuredTicks << " ticks\n";
    Out << "weight0,weight1,taken0,taken1,share0,expected0\n";
    Out << std::fixed << std::setprecision(4);

    constexpr std::int32_t Weights[][2] = {{1, 1}, {2, 1}, {3, 1}, {5, 1}, {1, 4}, {3, 2}};
    for (const auto& Pair : Weights)
    {
        Network Net;
        const NodeIndex A = Net.AddSegment(5);
        const NodeIndex B = Net.AddSegment(5);
        const NodeIndex Merger = Net.AddMerger(Pair[0], Pair[1]);
        const NodeIndex Exit = Net.AddSegment(5);
        Net.Link(Net.AddSource(), 0, A, 0);
        Net.Link(Net.AddSource(), 0, B, 0);
        Net.Link(A, 0, Merger, 0);
        Net.Link(B, 0, Merger, 1);
        Net.Link(Merger, 0, Exit, 0);
        Net.Link(Exit, 0, Net.AddSink(), 0);

        Simulation Sim(Net);
        for (int i = 0; i < MeasuredTicks; ++i)
        {
            Sim.Tick();
        }

        const double Taken0 = Sim.MergerTaken(Merger, 0);
        const double Taken1 = Sim.MergerTaken(Merger, 1);
        Out << Pair[0] << ',' << Pair[1] << ',' << static_cast<int>(Taken0) << ',' << static_cast<int>(Taken1) << ','
            << Taken0 / (Taken0 + Taken1) << ',' << static_cast<double>(Pair[0]) / (Pair[0] + Pair[1]) << "\n";
    }
}
}

int main(int ArgCount, char** Args)
{
    // Folder the CSV files go to
    const std::string Folder = ArgCount > 1 ? Args[1] : "results";
    std::error_code Ignored;
    std::filesystem::create_directories(Folder, Ignored);

    WriteMergerShare(Folder + "/merger_share.csv");
    if (!WriteTickBench(Folder + "/bench.csv"))
    {
        std::printf("Full and active versions ended in different states\n");
        return 1;
    }
    std::printf("Results written to %s\n", Folder.c_str());
    return 0;
}
