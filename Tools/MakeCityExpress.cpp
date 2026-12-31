// Optional, editable showcase. Generate the same ordinary PLRM layout for both hosts.
// python3 Scripts/splice_save.py Examples/GrandTourR40.sav build/CityExpress.bin Examples/CityExpress.sav
#include "LayoutBuilder.h"

using namespace example;

int main(int argc, char** argv) {
    Builder b;
    b.layout = Sandbox().layout();
    const Pose hall{{300, 310}, 0};
    const Id station = b.addRail("grand.hall", hall);
    const Id expressLine = b.addRail("long", {hall.world({0, -halfRun}), hall.yaw});
    const Id platformLine = b.addRail("long", {hall.world({0, halfRun}), hall.yaw});
    const Id city = b.addRail("city", {{380, 300}, 0});
    auto port = [&](Id id, int index) { return socketOf(b.piece(id), index); };
    auto turn = [&](Socket start) { return b.chain(b.chain(start, "gray.curve"), "gray.curve"); };

    // The outer circuit goes through the city arch and platform 1.
    b.chain(port(expressLine, 1), "gray.long");
    Socket next = turn(b.chain(port(city, 1), "gray.long"));
    next = turn(b.chain(b.chain(next, "gray.long"), "gray.long"));
    for (int i = 0; i < 4; ++i) {
        next = b.chain(next, "gray.long");
    }
    // The express runs against the build direction. It meets the points head-on.
    const Id points = b.addRail("gray.left", attach("gray.left", 1, next));
    Socket siding = b.chain(port(points, 2), "gray.curve");
    b.chain(b.chain(siding, "gray.long"), "gray.stop", 0);
    next = turn(port(points, 0));
    next = turn(b.chain(b.chain(next, "gray.long"), "gray.long"));
    b.chain(next, "gray.long", 1, 0, "approach");

    // Short, independently extendable sidings at the second platform and plaza.
    for (int i : {2, 3}) {
        b.chain(b.chain(port(platformLine, i - 2), "short"), "stop", 0);
        b.chain(port(city, i), "gray.stop", 0);
    }

    // Elevated loop spanning both lower lines. A pair of mirrored grades
    // brings the train down to the floor at the far end and back up again.
    auto trestle = [&](Socket socket) { b.addObject("strut", {{socket.pos.x, socket.pos.y}, socket.outwardYaw}); };
    auto high = [&](Socket socket, const char* key) {
        auto end = b.chain(socket, key);
        trestle(end);
        return end;
    };
    next = high(port(station, 0), "long");
    next = high(high(next, "curve"), "curve");
    next = b.chain(next, "bridge.blue");
    next = high(high(next, "curve"), "curve");
    for (int i = 0; i < 3; ++i) {
        next = high(next, "long");
    }
    next = b.chainVia(next, "incline.left", 1);
    next = b.chain(next, "long");
    next = high(next, "incline.right");
    b.chain(next, "long");

    Graph graph = b.graph();
    size_t sockets = 0;
    for (const auto& rail : b.placed) {
        sockets += rails().at(rail.key).ports.size();
    }
    require(graph.links().size() * 2 == sockets, "unconnected track in City Express");

    auto train = [&](Cursor at, double speed, std::initializer_list<const char*> consist) {
        Id parent = 0, engine = 0;
        for (const char* key : consist) {
            if (parent) {
                at = behind(graph, at, 16);
            }
            auto id = b.addObject(key, {});
            auto& car = b.layout.objects.at(id);
            car.at = at;
            car.parent = parent;
            car.speed = speed;
            car.running = !parent;
            if (!parent) {
                engine = id;
            }
            parent = id;
        }
        return engine;
    };
    const auto express = train({b.named.at("approach"), 0, 33, -1}, 27, {"express", "coach", "coach"});
    const auto local = train({station, 0, 26, 1}, 20, {"engine", "car"});
    const auto payload = encodeLayout(b.layout, graph);
    Sandbox check;
    require(check.load(payload) && check.save() == payload, "City Express round trip");
    bool platform = false, portal = false, overpass = false;
    for (int i = 0; i < 960; ++i) {
        check.tick(.25);
        const auto& ground = check.layout().objects.at(express);
        const auto& sky = check.layout().objects.at(local);
        require(ground.running && sky.running, "a train stopped");
        if (i > 300) {
            platform |= ground.at.id == expressLine;
            portal |= ground.at.id == city && ground.at.path == 0;
            overpass |= sky.at.id == station && sky.at.path == 0;
        }
    }
    require(platform && portal && overpass, "both trains must make repeated visits");

    // The switch faces the express. Exercise the siding independently of the
    // running template so opening the example always starts on the loop.
    require(check.load(payload) && check.operate(points), "set the city siding");
    for (int i = 0; i < 160 && check.layout().get(express)->running; ++i) {
        check.tick(.25);
    }
    const auto& parked = *check.layout().get(express);
    require(!parked.running && check.layout().get(parked.at.id)->key == "gray.stop", "reach siding buffer");
    require(check.layout().get(local)->running, "the local must keep running");
    std::ofstream out(argc > 1 ? argv[1] : "CityExpress.bin", std::ios::binary);
    out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    require(out.good(), "writing City Express");
    std::cout << "City Express: " << b.placed.size() << " rails, " << graph.links().size() << " links\n";
}
