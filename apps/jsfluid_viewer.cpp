#include <exception>
#include <iostream>

#include "jsfluid/app_config.hpp"
#include "viewer/app.hpp"

int main(int argc, char* argv[])
{
    try
    {
        const auto config = jsfluid::ParseArguments(argc, argv, jsfluid::ApplicationKind::Viewer);
        if (config.showHelp)
        {
            std::cout << jsfluid::Usage(argv[0], jsfluid::ApplicationKind::Viewer);
            return 0;
        }

        std::cout << "Controls:\n"
                  << "  Left-drag: inject velocity\n"
                  << "  Right-drag or Control-left-drag: inject density\n"
                  << "  V: cycle flat density, smooth density, and velocity\n"
                  << "  C: clear\n"
                  << "  Escape or Q: quit\n";
        jsfluid::viewer::App app(config);
        return app.Run();
    }
    catch (const std::exception &error)
    {
        std::cerr << "jsfluid_viewer: " << error.what() << "\n\n"
                  << jsfluid::Usage(argc > 0 ? argv[0] : "jsfluid_viewer",
                                    jsfluid::ApplicationKind::Viewer);
        return 1;
    }
}
