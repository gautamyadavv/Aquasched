#include <iostream>
#include <vector>
#include <string>
#include <iomanip>
#include <algorithm>
#include <limits>
#include <cmath>

using namespace std;

const int HOURS = 24;
const int MAX_SEARCH_HOUR = 200;

struct Job {
    int id;
    string name;
    string type;
    int arrival;
    int duration;
    int priority;
    int deadline;
    double powerKW;
};

struct Entry {
    int id;
    int start;
    int finish;
    double energy;
    double water;
    bool missed;
};

struct Result {
    string name;
    vector<Entry> entries;
    double energy = 0.0;
    double water = 0.0;
    int makespan = 0;
    int violations = 0;
};

struct Environment {
    double temp[HOURS];
    double humidity[HOURS];
};

void setEnvironment(Environment& env) {
    double temperature[24] = {
        35, 34, 32, 30, 28, 27,
        26, 25, 24, 23, 22, 21,
        20, 19, 19, 20, 22, 24,
        27, 30, 32, 34, 35, 36
    };
    double humidity[24] = {
        70, 65, 60, 55, 50, 48,
        45, 45, 45, 42, 40, 38,
        35, 35, 36, 38, 40, 42,
        45, 50, 55, 60, 65, 70
    };
    for (int i = 0; i < HOURS; i++) {
        int p = (14 + i) % HOURS;
        env.temp[p] = temperature[i];
        env.humidity[p] = humidity[i];
    }
}

int profileHour(int relativeHour) {
    return (14 + relativeHour) % HOURS;
}

string timeLabel(int relativeHour) {
    int totalMinutes = (14 * 60 + relativeHour * 60) % (24 * 60);
    int hour = totalMinutes / 60;
    int minute = totalMinutes % 60;
    string suffix = (hour >= 12) ? "PM" : "AM";
    int hour12 = hour % 12;
    if (hour12 == 0) hour12 = 12;
    return to_string(hour12) + ":" +
           (minute < 10 ? "0" : "") +
           to_string(minute) + " " + suffix;
}

int readInt(const string& prompt, int low, int high) {
    int value;
    while (true) {
        cout << prompt;
        if (cin >> value && value >= low && value <= high) return value;
        cout << "Invalid input. Enter a value from " << low << " to " << high << ".\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

double readDouble(const string& prompt, double low, double high) {
    double value;
    while (true) {
        cout << prompt;
        if (cin >> value && isfinite(value) && value >= low && value <= high) return value;
        cout << "Invalid input. Enter a value from " << low << " to " << high << ".\n";
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}

double hourlyIntensity(double temperature, double humidity, double baseIntensity) {
    double temperatureFactor = 1.0 + max(0.0, temperature - 20.0) * 0.015;
    double humidityFactor = 1.0 + max(0.0, humidity - 40.0) * 0.004;
    return baseIntensity * temperatureFactor * humidityFactor;
}

double estimateWater(const Job& job, int start, const Environment& env, double baseIntensity) {
    double totalWater = 0.0;
    for (int h = start; h < start + job.duration; h++) {
        int p = profileHour(h);
        double intensity = hourlyIntensity(env.temp[p], env.humidity[p], baseIntensity);
        double energyThisHour = job.powerKW;
        totalWater += energyThisHour * intensity;
    }
    return totalWater;
}

bool overlaps(int start, int finish, const vector<pair<int, int>>& occupied) {
    for (const auto& interval : occupied) {
        if (start < interval.second && finish > interval.first) return true;
    }
    return false;
}

int findEarliestFreeSlot(int earliest, int duration, const vector<pair<int, int>>& occupied) {
    for (int start = earliest; start <= MAX_SEARCH_HOUR; start++) {
        int finish = start + duration;
        if (!overlaps(start, finish, occupied)) return start;
    }
    return -1;
}

Result runFCFS(vector<Job> jobs, const Environment& env, double baseIntensity) {
    sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) {
        if (a.arrival != b.arrival) return a.arrival < b.arrival;
        return a.id < b.id;
    });
    Result result;
    result.name = "FCFS";
    int currentTime = 0;
    for (const auto& job : jobs) {
        int start = max(currentTime, job.arrival);
        int finish = start + job.duration;
        double energy = job.powerKW * job.duration;
        double water = estimateWater(job, start, env, baseIntensity);
        bool missed = finish > job.deadline;
        Entry entry{job.id, start, finish, energy, water, missed};
        result.entries.push_back(entry);
        result.energy += energy;
        result.water += water;
        result.makespan = max(result.makespan, finish);
        if (missed) result.violations++;
        currentTime = finish;
    }
    return result;
}

Result runAquaSched(vector<Job> jobs, const Environment& env, double baseIntensity) {
    sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) {
        if (a.deadline != b.deadline) return a.deadline < b.deadline;
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.arrival != b.arrival) return a.arrival < b.arrival;
        return a.id < b.id;
    });
    Result result;
    result.name = "AquaSched";
    vector<pair<int, int>> occupied;
    for (const auto& job : jobs) {
        int earliest = job.arrival;
        int latestFeasibleStart = job.deadline - job.duration;
        int bestStart = -1;
        double minimumWater = numeric_limits<double>::max();
        for (int candidate = earliest; candidate <= latestFeasibleStart; candidate++) {
            int finish = candidate + job.duration;
            if (overlaps(candidate, finish, occupied)) continue;
            double water = estimateWater(job, candidate, env, baseIntensity);
            if (water < minimumWater - 1e-9) {
                minimumWater = water;
                bestStart = candidate;
            } else if (fabs(water - minimumWater) <= 1e-9 &&
                       (bestStart == -1 || candidate < bestStart)) {
                bestStart = candidate;
            }
        }
        if (bestStart == -1) {
            bestStart = findEarliestFreeSlot(earliest, job.duration, occupied);
        }
        if (bestStart == -1) {
            cout << "Scheduling failed for job " << job.id << ".\n";
            continue;
        }
        int finish = bestStart + job.duration;
        double energy = job.powerKW * job.duration;
        double water = estimateWater(job, bestStart, env, baseIntensity);
        bool missed = finish > job.deadline;
        occupied.push_back({bestStart, finish});
        Entry entry{job.id, bestStart, finish, energy, water, missed};
        result.entries.push_back(entry);
        result.energy += energy;
        result.water += water;
        result.makespan = max(result.makespan, finish);
        if (missed) result.violations++;
    }
    sort(result.entries.begin(), result.entries.end(), [](const Entry& a, const Entry& b) {
        if (a.start != b.start) return a.start < b.start;
        return a.id < b.id;
    });
    return result;
}

void printEnvironment(const Environment& env) {
    cout << "\n========== ENVIRONMENT PROFILE ==========\n";
    cout << left << setw(12) << "Time" << setw(20) << "Temperature(C)" << "Humidity(%)\n";
    for (int relative = 0; relative < HOURS; relative++) {
        int p = profileHour(relative);
        cout << left << setw(12) << timeLabel(relative)
             << setw(20) << fixed << setprecision(1) << env.temp[p]
             << env.humidity[p] << "\n";
    }
}

void printWorkloads(const vector<Job>& jobs) {
    cout << "\n================ INPUT WORKLOADS ================\n";
    cout << left << setw(5) << "ID" << setw(18) << "Name" << setw(15) << "Type"
         << setw(14) << "Arrival" << setw(12) << "Duration" << setw(12) << "Power(kW)"
         << setw(10) << "Priority" << "Deadline\n";
    for (const auto& job : jobs) {
        cout << left << setw(5) << job.id << setw(18) << job.name << setw(15) << job.type
             << setw(14) << timeLabel(job.arrival) << setw(12) << job.duration
             << setw(12) << fixed << setprecision(2) << job.powerKW
             << setw(10) << job.priority << timeLabel(job.deadline) << "\n";
    }
}

void printResult(const Result& result, const vector<Job>& jobs) {
    cout << "\n================ " << result.name << " RESULTS ================\n";
    cout << left << setw(5) << "ID" << setw(18) << "Job" << setw(14) << "Start"
         << setw(14) << "Finish" << setw(14) << "Energy(kWh)"
         << setw(17) << "Est.Water(L)" << "Deadline\n";
    for (const auto& entry : result.entries) {
        string jobName = "Job_" + to_string(entry.id);
        for (const auto& job : jobs) if (job.id == entry.id) { jobName = job.name; break; }
        cout << left << setw(5) << entry.id << setw(18) << jobName
             << setw(14) << timeLabel(entry.start) << setw(14) << timeLabel(entry.finish)
             << setw(14) << fixed << setprecision(2) << entry.energy
             << setw(17) << entry.water << (entry.missed ? "MISSED" : "Met") << "\n";
    }
    cout << fixed << setprecision(2);
    cout << "\nTotal energy (kWh): " << result.energy << "\n";
    cout << "Estimated water (L): " << result.water << "\n";
    cout << "Makespan (hours): " << result.makespan << "\n";
    cout << "Deadline violations: " << result.violations << "\n";
}

void printComparison(const Result& fcfs, const Result& aqua) {
    cout << "\n========== FCFS vs AQUASCHED ==========\n";
    cout << left << setw(28) << "Metric" << setw(18) << "FCFS" << "AquaSched\n";
    cout << left << setw(28) << "Energy (kWh)" << setw(18) << fixed << setprecision(2)
         << fcfs.energy << aqua.energy << "\n";
    cout << left << setw(28) << "Estimated water (L)" << setw(18) << fcfs.water << aqua.water << "\n";
    cout << left << setw(28) << "Makespan (hours)" << setw(18) << fcfs.makespan << aqua.makespan << "\n";
    cout << left << setw(28) << "Deadline violations" << setw(18) << fcfs.violations << aqua.violations << "\n";
    if (fcfs.water > 0.0) {
        double reduction = (fcfs.water - aqua.water) / fcfs.water * 100.0;
        cout << "\nEstimated water reduction vs FCFS: " << reduction << "%\n";
        if (reduction > 1e-9) cout << "AquaSched has lower estimated water use.\n";
        else if (reduction < -1e-9) cout << "AquaSched has higher estimated water use.\n";
        else cout << "Both schedules have equal estimated water use.\n";
    } else {
        cout << "\nWater reduction percentage is undefined because FCFS water use is zero.\n";
    }
    cout << "\nNote: Water values are model estimates, not real-world measurements.\n";
}

int main() {
    cout << "====================================================\n";
    cout << " AquaSched: Water-Aware Workload Scheduler\n";
    cout << " C++ Simulation | Predefined Environment | No API\n";
    cout << "====================================================\n";
    Environment env;
    setEnvironment(env);
    cout << "\nEnvironment profile loaded successfully.\n";
    printEnvironment(env);
    cout << "\nWater model uses an assumed base intensity.\n";
    double baseIntensity = readDouble("\nEnter base water intensity (L/kWh, 0.01 to 10): ", 0.01, 10.0);
    int n = readInt("\nNumber of jobs (1 to 20): ", 1, 20);
    vector<Job> jobs;
    for (int i = 0; i < n; i++) {
        Job job;
        job.id = i + 1;
        cout << "\n========== JOB " << job.id << " ==========\n";
        cout << "Name (single word): ";
        cin >> job.name;
        cout << "Type (Training/Inference/Batch): ";
        cin >> job.type;
        job.arrival = readInt("Arrival hour (0 to 48; 0 = 2 PM): ", 0, 48);
        job.duration = readInt("Duration in hours (1 to 24): ", 1, 24);
        job.powerKW = readDouble("Average IT power (kW, 0.1 to 10000): ", 0.1, 10000);
        job.priority = readInt("Priority (1 low to 5 high): ", 1, 5);
        job.deadline = readInt("Deadline hour (0 to 72; 0 = 2 PM): ", 0, 72);
        jobs.push_back(job);
    }
    printWorkloads(jobs);
    Result fcfs = runFCFS(jobs, env, baseIntensity);
    Result aqua = runAquaSched(jobs, env, baseIntensity);
    printResult(fcfs, jobs);
    printResult(aqua, jobs);
    printComparison(fcfs, aqua);
    cout << "\n========== MODEL LIMITATIONS ==========\n";
    cout << "1. Environmental values are illustrative assumptions.\n";
    cout << "2. The 24-hour environmental profile repeats daily.\n";
    cout << "3. Water intensity is an estimated model, not a measured value.\n";
    cout << "4. AquaSched uses an earliest-deadline-first heuristic.\n";
    cout << "5. Minimum water is selected among available deadline-feasible slots.\n";
    cout << "6. Globally optimal scheduling is not guaranteed.\n";
    cout << "7. Infeasible deadlines are reported as violations.\n";
    cout << "8. Energy consumption is unchanged by scheduling in this model.\n";
    cout << "\nSimulation complete.\n";
    return 0;
}
