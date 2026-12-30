#include "experiment.h"

int main(int argc,char** argv) {
    if (argc<2) return 2;
    try {
        Experiment experiment(argv[1],Options(argc,argv));
        bool ok=experiment.run();
        experiment.radio.reset();
        Simulator::Destroy();
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
