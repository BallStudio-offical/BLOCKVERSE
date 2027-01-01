# BLOCKVERSE

**BLOCKVERSE** — независимая 3D-платформа для создания, запуска и публикации интерактивных миров и игр.

Проект строится как собственный движок и набор связанных приложений. Это не модификация Roblox и не использует его закрытый код или брендовые материалы.

## Текущий статус

**Этап 1 — фундамент C++20**

- [x] Базовая структура репозитория.
- [x] Переносимое ядро без обязательных сторонних библиотек.
- [x] Сцены, сущности и трансформации.
- [x] Базовая компонентная система сущностей.
- [x] Регистрация типов компонентов и сериализация пользовательских payload.
- [x] Формат сцен версии 2 с обратной совместимостью чтения версии 1.
- [x] Начальная 3D-математика: Vec2, Vec3, Vec4, Quaternion и Mat4.
- [x] Камера с view- и perspective-матрицами.
- [x] Модельная матрица для Transform.
- [x] Фиксированный шаг времени с ограничением скачков и догоняющих шагов.
- [x] Project-scoped AssetManager для безопасного поиска и чтения файлов.
- [x] Клиентские команды --load и --save.
- [x] Стартовый мир Projects/StarterWorld.bvxscene.
- [x] Автоматическая сборка и тесты через GitHub Actions (Ubuntu и Windows).
- [ ] Импорт и кеширование текстур/моделей.
- [ ] Графический backend и окно приложения.
- [ ] Рендеринг 3D-сцен.
- [ ] Физика.
- [ ] Редактор BLOCKVERSE Studio.
- [ ] Сетевые миры и сервер.

Отмеченные пункты отражают состояние репозитория, а не планируемые возможности.

## Требования

- CMake 3.20 или новее.
- Компилятор с поддержкой C++20: MSVC 2022, GCC 11+ или Clang 14+.

## Сборка

Из корня репозитория:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

На Windows можно использовать те же команды из Developer PowerShell for Visual Studio или обычного терминала с доступным CMake и MSVC.

## Запуск клиента

Создать демонстрационный мир и показать его содержимое:

```bash
./build/blockverse_client
```

Открыть стартовую сцену:

```bash
./build/blockverse_client --load Projects/StarterWorld.bvxscene
```

Открыть сцену и сохранить копию:

```bash
./build/blockverse_client --load Projects/StarterWorld.bvxscene --save Projects/MyWorld.bvxscene
```

На Windows исполняемый файл находится, например, в build/Release/blockverse_client.exe.

Команда --help выводит список параметров. Клиент пока консольный: 3D-окно и визуальный рендерер ещё не реализованы.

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

- Engine/ — библиотека движка.
- Client/ — приложение для запуска миров.
- Projects/ — примеры сцен.
- Studio/ — будущий редактор.
- Server/ — будущая серверная часть.
- Tests/ — автоматические тесты ядра и клиента.
- Docs/ — архитектура и документация.

## Принципы разработки

1. Сначала устойчивое и тестируемое ядро, затем графика и редактор.
2. Модули движка не должны зависеть от конкретной тестовой игры.
3. Сторонние зависимости подключаются явно и фиксируются в конфигурации сборки.
4. Новые возможности сопровождаются тестами и документацией.
5. Существующие функции не удаляются ради упрощения без отдельного обоснования.

## Лицензия

Лицензия проекта пока не выбрана. До её добавления не следует считать репозиторий опубликованным под какой-либо конкретной открытой лицензией.
