#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <limits>

using namespace std;

class PagingAgingSimulator {
public:
    PagingAgingSimulator(int numFrames, int bits = 8)
        : framesCount(numFrames), bits(bits), MSB(1u << (bits - 1)) {
        frames.resize(framesCount);
        reset();
    }

    void reset() {
        for (auto &fr : frames) {
            fr.page = -1;
            fr.age = 0;
        }
        faults = 0;
        refsProcessed = 0;
    }

    void processReference(int page) {
        // one clock tick shifts all aging counters
        for (auto &fr : frames) {
            fr.age >>= 1;
        }

        // check if page is already in memory 
        int hitIndex = findPage(page);
        if (hitIndex != -1) {
            frames[hitIndex].age |= MSB; // mark as recently used
            refsProcessed++;
            return;
        }

        // page fault
        faults++;

        int idx = findEmpty();
        if (idx == -1) {
            idx = findVictimBySmallestAge();
        }

        frames[idx].page = page;
        frames[idx].age = MSB; // newly referenced page gets MSB set
        refsProcessed++;
    }

    long long getFaults() const { return faults; }
    long long getRefsProcessed() const { return refsProcessed; }

private:
    struct Frame {
        int page;
        unsigned int age;
    };

    int framesCount;
    int bits;
    unsigned int MSB;

    vector<Frame> frames;
    long long faults = 0;
    long long refsProcessed = 0;

    int findPage(int page) const {
        for (int i = 0; i < framesCount; i++) {
            if (frames[i].page == page) return i;
        }
        return -1;
    }

    int findEmpty() const {
        for (int i = 0; i < framesCount; i++) {
            if (frames[i].page == -1) return i;
        }
        return -1;
    }

    int findVictimBySmallestAge() const {
        unsigned int bestAge = numeric_limits<unsigned int>::max();
        int victim = 0;

        for (int i = 0; i < framesCount; i++) {
            if (frames[i].age < bestAge) {
                bestAge = frames[i].age;
                victim = i;
            }
        }
        return victim;
    }
};

static bool readReferences(const string& filename, vector<int>& refs) {
    ifstream in(filename);
    if (!in) return false;

    int x;
    while (in >> x) {
        refs.push_back(x);
    }

    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        cout << "usage: " << argv[0] << " <references_file> <max_frames>\n";
        cout << "example: " << argv[0] << " refs.txt 50\n";
        return 1;
    }

    string filename = argv[1];
    int maxFrames = 0;

    try {
        maxFrames = stoi(argv[2]);
    } catch (...) {
        cout << "error: max_frames should be a valid number\n";
        return 1;
    }

    if (maxFrames <= 0) {
        cout << "error: max_frames must be greater than 0\n";
        return 1;
    }

    vector<int> refs;
    cout << "reading page references from file: " << filename << " ...\n";

    if (!readReferences(filename, refs) || refs.empty()) {
        cout << "error: could not open the file, or the file is empty\n";
        cout << "please check the file path and make sure it contains integer page references\n";
        return 1;
    }

    cout << "total references read: " << refs.size() << "\n";
    cout << "running aging simulation for frame counts from 1 to " << maxFrames << " ...\n";

    ofstream csv("results.csv");
    if (!csv) {
        cout << "error: could not create results.csv\n";
        return 1;
    }

    csv << "frames,faults_per_1000,total_faults,total_refs\n";

    for (int f = 1; f <= maxFrames; f++) {
        PagingAgingSimulator sim(f, 8);

        for (int p : refs) {
            sim.processReference(p);
        }

        long long faults = sim.getFaults();
        double per1000 = (double)faults * 1000.0 / (double)sim.getRefsProcessed();

        csv << f << "," << per1000 << "," << faults << "," << sim.getRefsProcessed() << "\n";

        // progress output (simple and readable)
        if (f == 1 || f == maxFrames || (f % 5 == 0)) {
            cout << "frames = " << f
                 << " | page faults = " << faults
                 << " | faults per 1000 = " << per1000 << "\n";
        }
    }

    csv.close();

    // create a gnuplot script so plotting is supported directly
    ofstream gp("plot.gp");
    if (gp) {
        gp << "set datafile separator ','\n";
        gp << "set title 'aging algorithm: page faults per 1000 vs number of frames'\n";
        gp << "set xlabel 'number of page frames'\n";
        gp << "set ylabel 'page faults per 1000 memory references'\n";
        gp << "set grid\n";
        gp << "plot 'results.csv' using 1:2 with linespoints title 'aging'\n";
        gp << "pause -1\n";
        gp.close();
    }

    cout << "\nfinished successfully.\n";
    cout << "results saved to results.csv\n";
    cout << "plot script saved to plot.gp\n";
    cout << "you can plot using excel, or run: gnuplot plot.gp\n";

    return 0;
}