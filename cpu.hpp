#pragma once
float sampleCpu() {
    static unsigned long long previousTotal = 0, previousIdle = 0;
    std::ifstream stat("/proc/stat");
    std::string cpu;
    stat >> cpu;
    unsigned long long total = 0, idle = 0, value;
    for (int i = 0; i < 8; ++i) {
        if (!(stat >> value))
            return 0;
        total += value;
        if (i == 3 || i == 4)
            idle += value;
    }
    float load = 0;
    if (previousTotal && total > previousTotal && idle >= previousIdle)
        load = 1.f - float(idle - previousIdle) / float(total - previousTotal);
    previousTotal = total;
    previousIdle = idle;
    return std::clamp(load, 0.f, 1.f);
}
