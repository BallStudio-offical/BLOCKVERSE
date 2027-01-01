# BLOCKVERSE

**BLOCKVERSE** — независимая 3D-платформа для создания, запуска и публикации интерактивных миров и игр.

Проект строится как собственный движок и набор связанных приложений. Это не модификация Roblox и не использует его закрытый код или брендовые материалы.

## Текущий статус

**Этап 1 — фундамент C++20 и первые отдельные приложения**

- [x] Базовая структура репозитория и CMake.
- [x] Переносимое ядро C++20.
- [x] Сцены, сущности, трансформации и компонентная система.
- [x] Регистрация типов компонентов и сериализация пользовательских payload.
- [x] Формат сцен версии 2 с обратной совместимостью чтения версии 1.
- [x] 3D-математика: Vec2, Vec3, Vec4, Quaternion и Mat4.
- [x] Камера с view- и perspective-матрицами.
- [x] Модельная матрица для Transform.
- [x] Фиксированный шаг времени с ограничением скачков и догоняющих шагов.
- [x] Project-scoped AssetManager для безопасного поиска и чтения файлов.
- [x] Консольный клиент с командами --load и --save.
- [x] Интерактивный 3D Viewer на raylib 6.2 для просмотра сцен.
- [x] Отдельный BLOCKVERSE Player с меню, локальным запуском, third-person управлением, прыжком, паузой ESC и ранним TCP-подключением к Dedicated Server.
- [x] Стартовый мир Projects/StarterWorld.bvxscene.
- [x] GitHub Actions: сборка и CTest на Windows и Ubuntu.
- [ ] Импорт и кеширование текстур/моделей.
- [ ] Полноценная система материалов и освещения.
- [x] Первый GUI-прототип BLOCKVERSE Studio: дерево объектов, выбор, добавление/удаление Part, трансформации и сохранение сцены.
- [ ] Полноценный BLOCKVERSE Studio: импорт ресурсов, инспектор с числовыми полями, undo/redo, скрипты и публикация Place.
- [ ] Физика.
- [ ] Скриптовая система проектов.
- [x] Первый отдельный headless TCP Dedicated Server: загрузка сцены, Place ID, лимит игроков, подключение, базовые события и ретрансляция состояния.
- [ ] Полноценная сетевая игра: авторитетная симуляция, аутентификация, защищённые билеты входа, registry/provisioning и автоматический matchmaking.

Отмеченные пункты отражают состояние репозитория, а не планируемые возможности. Текущий Viewer представляет каждую сущность кубом-заглушкой; он пока не загружает пользовательские mesh-модели и текстуры.

## Требования

- CMake 3.20 или новее.
- Компилятор с поддержкой C++20: MSVC 2022, GCC 11+ или Clang 14+.
- Подключение к интернету при первой конфигурации CMake: raylib 6.2 загружается через FetchContent.
- Для графического запуска — рабочая desktop-среда с поддержкой OpenGL.

## Сборка

Из корня репозитория:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

На Windows можно использовать Developer PowerShell for Visual Studio или обычный терминал с доступным CMake и MSVC.

Чтобы собрать только ядро и консольный клиент без загрузки raylib:

```bash
cmake -S . -B build -DBLOCKVERSE_BUILD_VIEWER=OFF -DBLOCKVERSE_BUILD_PLAYER=OFF -DBLOCKVERSE_BUILD_STUDIO=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## Запуск 3D Viewer

```bash
./build/blockverse_viewer
```

Открыть конкретную сцену:

```bash
./build/blockverse_viewer --load Projects/StarterWorld.bvxscene
```

На Windows исполняемый файл находится, например, в `build/Release/blockverse_viewer.exe`.

Управление:

- **WASD** — перемещение камеры.
- **Мышь** — осмотр.
- **Колесо мыши** — масштабирование.
- **F11** — полноэкранный режим.
- **Esc** — закрыть Viewer.

Viewer загружает объекты из файла сцены и показывает их в простом 3D-пространстве. Сейчас геометрия всех сущностей — стандартный куб; импорт моделей, текстуры, материалы, редактирование объектов и сохранение из графического интерфейса ещё не реализованы.

## Запуск консольного клиента

Создать демонстрационный мир и показать его содержимое:

```bash
./build/blockverse_client
```

Открыть стартовую сцену и сохранить копию:

```bash
./build/blockverse_client --load Projects/StarterWorld.bvxscene --save Projects/MyWorld.bvxscene
```

Команда `--help` выводит список параметров.

## Быстрый прототип создания карты

Ветка `prototype/browser-studio` добавляет браузерный 3D-прототип `Prototype/Studio.html`: создание блоков и платформ, блочного персонажа из редактируемых частей и экспорт `.bvxscene` для текущих Player/Server. Инструкция по запуску и тесту с другом: [Docs/PROTOTYPE_RU.md](Docs/PROTOTYPE_RU.md). Это ранний локальный workflow, не публичный каталог плейсов и не автоматический matchmaking.

## BLOCKVERSE Studio

Отдельный редактор сцен:

```powershell
.\build\Release\blockverse_studio.exe --scene Projects\StarterWorld.bvxscene
```

В текущем редакторе есть дерево объектов, выбор сущности, добавление и удаление Part, просмотр трансформаций, включение/отключение сущности, перемещение стрелками, изменение высоты PageUp/PageDown, поворот Q/E, масштабирование +/- и сохранение Ctrl+S. Также можно нажать Save в верхней панели.

Пока это ранний редактор сцен: нет импорта моделей/текстур, drag-and-drop, полноценного инспектора числовых полей, undo/redo, скриптового редактора, физического preview и системы публикации Place.

## BLOCKVERSE Player

Отдельное игровое приложение:

```powershell
.\build\Release\blockverse_player.exe
```

В стартовом меню можно запустить локальный мир или подключиться к серверу по адресу, имени игрока и Place ID. Player проверяет Place ID в ответе сервера и не продолжает вход, если подключён сервер другого плейса. Серверный порт на первом этапе — TCP 27015. Во время игры: WASD — движение, мышь — обзор, Space — прыжок, Shift — бег, ESC — пауза. В сетевом режиме Player отправляет координаты персонажа и отображает получаемые состояния других игроков.

Это ранний клиентский прототип: пока нет полноценной системы аккаунтов, каталога игр, выбора Place из веб-платформы, безопасных join tickets, репликации физики и готовой инфраструктуры матчмейкинга.

## Dedicated Server (первый сетевой этап)

Сервер собирается отдельно от графического Viewer и не открывает окно. В Windows-пакете можно запустить `START_SERVER.bat` двойным щелчком — он поднимет пример Place `parkour-main` на TCP-порту 27015:

```powershell
.\build\Release\blockverse_server.exe --place-id parkour-main --scene Projects\StarterWorld.bvxscene --port 27015 --max-players 12
```

Параметры:
- `--place-id` — идентификатор конкретного Place;
- `--scene` — загружаемая сцена;
- `--port` — TCP-порт (по умолчанию 27015);
- `--max-players` — лимит игроков (по умолчанию 12);
- `--bind` — сетевой адрес (по умолчанию 0.0.0.0).

Краткая документация протокола и ограничений: [Docs/DEDICATED_SERVER.md](Docs/DEDICATED_SERVER.md). Инструкция по запуску трёх Windows-приложений: [Docs/QUICK_START_RU.md](Docs/QUICK_START_RU.md).

Это ранний сетевой фундамент, а не готовая публичная multiplayer-платформа. В частности, пока нет авторизации, шифрования, центрального каталога инстансов, автоматического запуска новых серверов, relay/NAT traversal и полноценной серверной физики. Не выставляйте этот прототип в недоверенную публичную сеть.

## Использование ресурсов в C++

```cpp
#include "blockverse/assets/AssetManager.hpp"

blockverse::AssetManager assets{"Projects/MyGame"};
const auto textureBytes = assets.readBinary("assets/textures/ground.png");

if (!textureBytes) {
    // Обработать ошибку загрузки ресурса.
}
```

## Пользовательские компоненты

Компоненты регистрируются в начале работы приложения. Каждый компонент должен предоставлять стабильный идентификатор типа и методы сериализации:

```cpp
#include "blockverse/scene/Component.hpp"
#include "blockverse/scene/ComponentRegistry.hpp"

#include <istream>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>

class HealthComponent final : public blockverse::Component {
public:
    std::string_view typeId() const noexcept override { return "game.health"; }

    bool serialize(std::ostream& out, std::string* error) const override {
        out << health;
        return static_cast<bool>(out);
    }

    bool deserialize(std::istream& in, std::string* error) override {
        return static_cast<bool>(in >> health);
    }

    int health{100};
};

blockverse::ComponentRegistry::instance().registerType(
    "game.health", [] { return std::make_unique<HealthComponent>(); });
```

Формат сцены версии 2 сохраняет payload зарегистрированных компонентов. Старые сцены версии 1 продолжают загружаться.

## Структура

- `Engine/` — библиотека движка.
- `Client/` — консольный клиент и 3D Viewer.
- `Player/` — отдельное игровое приложение.
- `Projects/` — примеры сцен.
- `Studio/` — отдельный редактор сцен.
- `Server/` — отдельный headless Dedicated Server.
- `Tests/` — автоматические тесты ядра и клиента.
- `Docs/` — архитектура и документация.

## Следующая пользовательская сборка

Требования к следующему этапу собраны в [Docs/NEXT_BUILD.md](Docs/NEXT_BUILD.md). Правила автоматического подбора и прав игроков описаны в [Docs/MATCHMAKING_AND_SERVER_RULES.md](Docs/MATCHMAKING_AND_SERVER_RULES.md). В документе зафиксированы главное меню, third-person управление с захватом курсора, ESC-пауза, рабочая BLOCKVERSE Studio и Windows Dedicated Server с сетевой синхронизацией. Это целевые требования, а не уже реализованные функции.

## Принципы разработки

1. Сначала устойчивое и тестируемое ядро, затем графика и редактор.
2. Модули движка не должны зависеть от конкретной тестовой игры.
3. Сторонние зависимости подключаются явно и фиксируются в конфигурации сборки.
4. Новые возможности сопровождаются тестами и документацией.
5. Существующие функции не удаляются ради упрощения без отдельного обоснования.

## Лицензия

Лицензия проекта пока не выбрана. До её добавления не следует считать репозиторий опубликованным под какой-либо конкретной открытой лицензией.
