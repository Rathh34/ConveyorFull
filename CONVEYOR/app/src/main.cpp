#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>

#include <SFML/Graphics.hpp>
#include <imgui-SFML.h>
#include <imgui.h>

#include "ConveyorCore/Factory.h"
#include "Scenarios.h"
#include "View.h"

using namespace ConveyorCore;

namespace
{
constexpr unsigned WindowWidth = 1920;
constexpr unsigned WindowHeight = 1080;

constexpr int GridWidth = 60;
constexpr int GridHeight = 33;

/* UI font size in a 1920x1080 window, twice ImGui's default */
constexpr float UiFontSize = 26.f;

/* Tools in key order, 1 to 5 */
constexpr NodeKind Tools[] = {NodeKind::Segment, NodeKind::Source, NodeKind::Sink, NodeKind::Splitter, NodeKind::Merger};
constexpr const char* ToolNames[] = {"Belt", "Source", "Sink", "Splitter", "Merger"};

/* Thin lines between tiles, built once */
sf::VertexArray BuildGrid()
{
    const sf::Color LineColor(45, 45, 50);
    sf::VertexArray Lines(sf::PrimitiveType::Lines);

    for (int x = 0; x <= GridWidth; ++x)
    {
        const float Px = x * TileSize;
        Lines.append({{Px, 0.f}, LineColor});
        Lines.append({{Px, GridHeight * TileSize}, LineColor});
    }
    for (int y = 0; y <= GridHeight; ++y)
    {
        const float Py = y * TileSize;
        Lines.append({{0.f, Py}, LineColor});
        Lines.append({{GridWidth * TileSize, Py}, LineColor});
    }
    return Lines;
}

/* Everything the panel and the keys can change */
struct AppState
{
    Factory World{GridWidth, GridHeight};
    View Display;

    // Simulation runs at its own fixed rate, rendering just follows
    float SimStep = 0.1f;
    float Accumulator = 0.f;
    bool bPaused = false;
    bool bActive = false;
    /* Smoothed cost of one tick, in microseconds */
    float TickMicros = 0.f;

    int Tool = 0;
    Direction Facing = Direction::Right;
};

void LoadScenario(AppState& App, const Layout& Grid)
{
    App.World.Load(Grid);
    App.Display.Reset(App.World);
    App.Accumulator = 0.f;
}

void TickOnce(AppState& App)
{
    const auto Start = std::chrono::steady_clock::now();
    App.World.Tick();
    const float Micros = std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - Start).count();

    App.TickMicros += (Micros - App.TickMicros) * 0.1f;
    App.Display.OnTick(App.World);
}

/* Left button places the current tool, right button removes. Both keep working while the button is held */
void EditUnderMouse(AppState& App, std::int32_t X, std::int32_t Y)
{
    const Tile& Current = App.World.Grid().At(X, Y);
    Result Outcome = Result::Ok;
    bool bEdited = false;

    if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left))
    {
        // Skipped when the tile is already what the tool would place, a rebuild every frame would be wasted
        if (!Current.bPlaced || Current.Kind != Tools[App.Tool] || Current.Facing != App.Facing)
        {
            Outcome = App.World.Place(X, Y, Tools[App.Tool], App.Facing);
            bEdited = true;
        }
    }
    else if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Right) && Current.bPlaced)
    {
        Outcome = App.World.Remove(X, Y);
        bEdited = true;
    }

    if (Outcome != Result::Ok)
    {
        App.Display.Flash(X, Y);
    }
    else if (bEdited)
    {
        App.Display.Reset(App.World);
    }
}

void ToggleMachine(AppState& App, std::int32_t X, std::int32_t Y)
{
    const NodeIndex Machine = App.World.Built().TileNode[App.World.Grid().TileIndex(X, Y)];
    if (Machine != InvalidIndex)
    {
        App.World.SetRunning(X, Y, !App.World.Sim().IsRunning(Machine));
    }
}

void HandleKey(AppState& App, sf::Keyboard::Key Key, std::int32_t MouseX, std::int32_t MouseY)
{
    if (Key >= sf::Keyboard::Key::Num1 && Key <= sf::Keyboard::Key::Num5)
    {
        App.Tool = static_cast<int>(Key) - static_cast<int>(sf::Keyboard::Key::Num1);
        return;
    }
    switch (Key)
    {
    case sf::Keyboard::Key::R: App.Facing = Clockwise(App.Facing); break;
    case sf::Keyboard::Key::Space: App.bPaused = !App.bPaused; break;
    case sf::Keyboard::Key::N:
        App.bPaused = true;
        TickOnce(App);
        break;
    case sf::Keyboard::Key::T:
        if (App.World.Grid().Contains(MouseX, MouseY))
        {
            ToggleMachine(App, MouseX, MouseY);
        }
        break;
    default: break;
    }
}

void DrawMachineList(AppState& App)
{
    const Layout& Grid = App.World.Grid();
    for (std::int32_t Y = 0; Y < Grid.Height(); ++Y)
    {
        for (std::int32_t X = 0; X < Grid.Width(); ++X)
        {
            const Tile& Current = Grid.At(X, Y);
            if (!Current.bPlaced || (Current.Kind != NodeKind::Source && Current.Kind != NodeKind::Sink))
            {
                continue;
            }
            bool bRunning = App.World.Sim().IsRunning(App.World.Built().TileNode[Grid.TileIndex(X, Y)]);
            ImGui::PushID(Grid.TileIndex(X, Y));
            if (ImGui::Checkbox("##Running", &bRunning))
            {
                App.World.SetRunning(X, Y, bRunning);
            }
            ImGui::SameLine();
            ImGui::Text("%s (%d, %d)", Current.Kind == NodeKind::Source ? "Source" : "Sink", X, Y);
            ImGui::PopID();
        }
    }
}

void DrawPanel(AppState& App)
{
    const Simulation& Sim = App.World.Sim();

    ImGui::Begin("Conveyor", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("Core %s", Version);
    ImGui::Text("Tick %llu", static_cast<unsigned long long>(Sim.TickCount()));
    ImGui::Text("Items in flight %u", Sim.Produced() - Sim.Consumed());
    ImGui::Text("Produced %u  Consumed %u", Sim.Produced(), Sim.Consumed());
    ImGui::Text("Blocked tiles %d", App.Display.BlockedCount());
    ImGui::Text("Cells visited %u / %d", Sim.CellsVisited(), static_cast<int>(Sim.Cells().size()));
    ImGui::Text("Tick time %.2f us", App.TickMicros);

    ImGui::SeparatorText("Simulation");
    ImGui::SliderFloat("Sim step (s)", &App.SimStep, 0.01f, 0.5f);
    ImGui::Checkbox("Paused", &App.bPaused);
    ImGui::SameLine();
    if (ImGui::Button("Step"))
    {
        App.bPaused = true;
        TickOnce(App);
    }
    if (ImGui::Checkbox("Active version", &App.bActive))
    {
        App.World.SetMode(App.bActive ? TickMode::Active : TickMode::Full);
    }

    // Shared settings rebuild the network, the view has to forget its cell indices
    BuildSettings Settings = App.World.Settings();
    bool bChanged = ImGui::SliderInt("Source period", &Settings.SourcePeriod, 1, 20);
    bChanged |= ImGui::SliderInt("Sink period", &Settings.SinkPeriod, 1, 20);
    bChanged |= ImGui::SliderInt2("Merger weights", Settings.MergerWeights.data(), 1, 8);
    if (bChanged)
    {
        App.World.SetSettings(Settings);
        App.Display.Reset(App.World);
    }

    ImGui::SeparatorText("Scenario");
    if (ImGui::Button("Y"))
    {
        LoadScenario(App, Scenarios::MakeY(GridWidth, GridHeight));
    }
    ImGui::SameLine();
    if (ImGui::Button("Loop"))
    {
        LoadScenario(App, Scenarios::MakeLoop(GridWidth, GridHeight));
    }
    ImGui::SameLine();
    if (ImGui::Button("Merger"))
    {
        LoadScenario(App, Scenarios::MakeMerger(GridWidth, GridHeight));
    }
    ImGui::SameLine();
    if (ImGui::Button("Empty"))
    {
        LoadScenario(App, Layout(GridWidth, GridHeight));
    }

    ImGui::SeparatorText("Tool");
    for (int Index = 0; Index < 5; ++Index)
    {
        ImGui::RadioButton(ToolNames[Index], &App.Tool, Index);
        if (Index < 4)
        {
            ImGui::SameLine();
        }
    }
    ImGui::TextDisabled("1-5 tool, R rotate, left place, right remove");
    ImGui::TextDisabled("Space pause, N step, T stop or start machine");

    ImGui::SeparatorText("Machines");
    DrawMachineList(App);
    ImGui::End();
}
}

int main()
{
    sf::RenderWindow Window(sf::VideoMode({WindowWidth, WindowHeight}), "Conveyor");
    Window.setVerticalSyncEnabled(true);
    if (!ImGui::SFML::Init(Window, false))
    {
        return 1;
    }

    ImFontConfig FontConfig;
    FontConfig.SizePixels = UiFontSize;
    ImGui::GetIO().Fonts->AddFontDefault(&FontConfig);
    if (!ImGui::SFML::UpdateFontTexture())
    {
        return 1;
    }
    ImGui::GetStyle().ScaleAllSizes(UiFontSize / 13.f);
    const ImGuiStyle BaseStyle = ImGui::GetStyle();

    const sf::VertexArray Grid = BuildGrid();
    AppState App;
    LoadScenario(App, Scenarios::MakeY(GridWidth, GridHeight));

    sf::Clock FrameClock;
    while (Window.isOpen())
    {
        // Tile under the mouse, in grid coordinates whatever the window size
        const sf::Vector2f MouseWorld = Window.mapPixelToCoords(sf::Mouse::getPosition(Window));
        const std::int32_t MouseX = MouseWorld.x < 0.f ? -1 : static_cast<std::int32_t>(MouseWorld.x / TileSize);
        const std::int32_t MouseY = MouseWorld.y < 0.f ? -1 : static_cast<std::int32_t>(MouseWorld.y / TileSize);

        while (const std::optional Event = Window.pollEvent())
        {
            ImGui::SFML::ProcessEvent(Window, *Event);
            if (Event->is<sf::Event::Closed>())
            {
                Window.close();
            }
            else if (const auto* Key = Event->getIf<sf::Event::KeyPressed>())
            {
                if (!ImGui::GetIO().WantCaptureKeyboard)
                {
                    HandleKey(App, Key->code, MouseX, MouseY);
                }
            }
        }

        // UI follows the window size, 1 at 1920x1080. Floored because a tiny window would scale some style sizes to 0, which ImGui asserts on
        const sf::Vector2f Size(Window.getSize());
        const float UiScale = std::max(std::min(Size.x / WindowWidth, Size.y / WindowHeight), 0.25f);
        ImGui::GetIO().FontGlobalScale = UiScale;
        ImGui::GetStyle() = BaseStyle;
        ImGui::GetStyle().ScaleAllSizes(UiScale);

        const sf::Time FrameTime = FrameClock.restart();
        ImGui::SFML::Update(Window, FrameTime);

        const bool bMouseOnGrid = Window.hasFocus() && !ImGui::GetIO().WantCaptureMouse && App.World.Grid().Contains(MouseX, MouseY);
        if (bMouseOnGrid)
        {
            EditUnderMouse(App, MouseX, MouseY);
        }

        if (!App.bPaused)
        {
            App.Accumulator += FrameTime.asSeconds();
            while (App.Accumulator >= App.SimStep)
            {
                TickOnce(App);
                App.Accumulator -= App.SimStep;
            }
        }

        DrawPanel(App);

        // Items are drawn part of the way to their new tile, so they glide instead of jumping once per tick
        const float Alpha = App.bPaused ? 1.f : std::min(App.Accumulator / App.SimStep, 1.f);

        Window.clear(sf::Color(25, 25, 28));
        Window.draw(Grid);
        App.Display.Draw(Window, App.World, Alpha, FrameTime.asSeconds());
        if (bMouseOnGrid)
        {
            App.Display.DrawGhost(Window, MouseX, MouseY, Tools[App.Tool], App.Facing);
        }
        ImGui::SFML::Render(Window);
        Window.display();
    }

    ImGui::SFML::Shutdown();
    return 0;
}
