#include "blockverse/core/Logger.hpp"
#include "blockverse/core/Version.hpp"
#include "blockverse/scene/Scene.hpp"

#include <iostream>

int main() {
    using namespace blockverse;

    Logger::info("Starting BLOCKVERSE client.");

    Scene scene{"Main Scene"};
    Entity& player = scene.createEntity("Player");
    player.transform().position = {0.0F, 1.0F, 0.0F};

    std::cout << "BLOCKVERSE "
              << Version::major << '.'
              << Version::minor << '.'
              << Version::patch << '\n';
    std::cout << "Scene: " << scene.name() << '\n';
    std::cout << "Entities: " << scene.entityCount() << '\n';
    std::cout << "Player position: ("
              << player.transform().position.x << ", "
              << player.transform().position.y << ", "
              << player.transform().position.z << ")\n";

    Logger::info("Client initialized successfully.");
    return 0;
}
