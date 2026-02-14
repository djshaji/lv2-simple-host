/*
 * LV2 Plugin Host - GTK4 Main Application
 * 
 * A graphical interface for discovering, loading, and controlling LV2 plugins
 * 
 * Features:
 * - Plugin discovery and selection
 * - Real-time parameter control
 * - Port visualization
 * - State management (save/load)
 * - Tab-based interface for organized access
 */

#include "lv2_gtk4_host.h"
#include <iostream>

int main(int argc, char* argv[]) {
    try {
        LV2GTK4Host::LV2HostApplication app(argc, argv);
        return app.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }
}
