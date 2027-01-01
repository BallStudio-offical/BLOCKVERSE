#include "blockverse/core/Logger.hpp"
#include "blockverse/core/Version.hpp"
#include "blockverse/scene/Scene.hpp"
#include "blockverse/scene/SceneSerializer.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {
void printHelp() {
    std::cout
        << "BLOCKVERSE Client " << blockverse::Version::major << '.'
        << blockverse::Version::minor << '.' << blockverse::Version::patch << '\n'
        << "Usage:\n"
        << "  blockverse_client [--load <scene.bvxscene>] [--save <scene.bvxscene>]\n"
        << "  blockverse_client --help\n\n"
        << "Options:\n"
        << "  --load PATH   Load a scene from a BLOCKVERSE scene file.\n"
        << "  --save PATH   Save the current scene to a BLOCKVERSE scene file.\n"
        << "  --help        Show this help message.\n\n"
        << "When --load is omitted, a small demo scene is created.";
}

bool readPathArgument(int argc, char* argv[], int& index, std::filesystem::path& output) {
    if (index + 1 >= argc) {
        blockverse::Logger::error(std::string("Missing path after ") + argv[index]);
        return false;
    }
    output = std::filesystem::path{argv[++index]};
    if (output.empty()) {
        blockverse::Logger::error("The file path cannot be empty.");
        return false;
    }
    return true;
}
} // namespace

int main(int argc, char* argv[]) {
    using namespace blockverse;

    std::filesystem::path loadPath;
    std::filesystem::path savePath;

    for (int index = 1; index < argc; ++index) {
        const std::string argument{argv[index]};
        if (argument == "--help" || argument == "-h") {
            printHelp();
            return 0;
        }
        if (argument == "--load") {
            if (!loadPath.empty() || !readPathArgument(argc, argv, index, loadPath)) {
                Logger::error("--load may be provided only once.");
                return 2;
            }
            continue;
        }
        if (argument == "--save") {
            if (!savePath.empty() || !readPathArgument(argc, argv, index, savePath)) {
                Logger::error("--save may be provided only once.");
                return 2;
            }
            continue;
        }

        Logger::error(std::string("Unknown argument: ") + argument);
        printHelp();
        return 2;
    }

    Logger::info("Starting BLOCKVERSE client.");
    Scene scene{"BLOCKVERSE Demo World"};

    if (!loadPath.empty()) {
        std::ifstream input{loadPath};
        if (!input) {
            Logger::error(std::string("Unable to open scene: ") + loadPath.string());
            return 3;
        }

        std::string error;
        if (!SceneSerializer::load(scene, input, &error)) {
            Logger::error(std::string("Unable to load scene: ") + error);
            return 4;
        }
        Logger::info(std::string("Loaded scene: ") + loadPath.string());
    } else {
        Entity& spawn = scene.createEntity("Spawn Point");
        spawn.transform().position = {0.0F, 0.0F, 0.0F};

        Entity& player = scene.createEntity("Player");
        player.transform().position = {0.0F, 1.0F, 0.0F};
        Logger::info("Created the built-in demo scene.");
    }

    std::cout << "BLOCKVERSE "
              << Version::major << '.'
              << Version::minor << '.'
              << Version::patch << '\n';
    std::cout << "Scene: " << scene.name() << '\n';
    std::cout << "Entities: " << scene.entityCount() << '\n';

    for (const Entity& entity : scene.entities()) {
        const Vec3& position = entity.transform().position;
        std::cout << "  [" << entity.id() << "] " << entity.name()
                  << (entity.isActive() ? "" : " (inactive)")
                  << " position=(" << position.x << ", "
                  << position.y << ", " << position.z << ")\n";
    }

    if (!savePath.empty()) {
        std::ofstream output{savePath, std::ios::trunc};
        if (!output) {
            Logger::error(std::string("Unable to create scene file: ") + savePath.string());
            return 5;
        }

        std::string error;
        if (!SceneSerializer::save(scene, output, &error)) {
            Logger::error(std::string("Unable to save scene: ") + error);
            return 6;
        }
        Logger::info(std::string("Saved scene: ") + savePath.string());
    }

    Logger::info("Client finished successfully.");
    return 0;
}
