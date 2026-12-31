#pragma once

#include "Frame.h"
#include "Rail.h"
#include <deque>
#include <set>

namespace play {

inline constexpr double couplingDistance = 16.; // cm along the rail between vehicle centres

// Vertically separated trains can pass at a grade-separated crossing.
inline bool sameTrainLevel(Vec3 a, Vec3 b) {
    return std::abs(a.z - b.z) < 9.;
}

// A circular buffer alone would stop two trains running side by side in
// Grand Central. Keep that buffer at crossings and along the same line.
inline bool trainConflict(Sample a, Sample b, double clearance = 14.5) {
    const auto delta = b.pos - a.pos;
    if (!sameTrainLevel(a.pos, b.pos) || delta.length() >= clearance) {
        return false;
    }
    const auto lateral = [](Vec3 v) { return Vec3{-v.y, v.x, 0}.unit(); };
    const auto n = lateral(a.tangent), m = lateral(b.tangent);
    const double overlap = railWidth + clearance * .5 * std::abs(n.x * m.y - n.y * m.x);
    return std::abs(delta.dot(n)) < overlap && std::abs(delta.dot(m)) < overlap;
}

struct Object {
    Id id = 0;
    std::string key;
    Pose pose{};
    int branch = 0;
    bool stored = false;
    Cursor at{};
    Id parent = 0; // coupled to the preceding vehicle
    double speed = 27; // signed motor setting in cm/s
    bool running = false;
    VehicleRole role = VehicleRole::None; // Resolved from the catalogue at creation and load.
    // Transient motion. Saves keep the throttle and cursor, not the last hill or bend.
    double speedBias = 0; // change in speed magnitude, shared through the engine
    double roll = 0;      // each car's sprung body leans independently
    void setSpeedBias(double bias) {
        // Motor torque keeps a slow train climbing. The drive freewheels downhill.
        speedBias = std::max(bias, -.52 * std::abs(speed));
    }
    double travelSpeed() const { return running ? std::copysign(std::abs(speed) + speedBias, speed) : 0.; }
    bool motor() const { return role == VehicleRole::Engine; }
    bool carriage() const { return role == VehicleRole::Carriage; }
    bool vehicle() const { return role != VehicleRole::None; }
    // Only a cargo truck can park independently of the rail graph.
    bool onFloor() const { return !at.id && cargoTruck(key); }
    Sample vehicleSample(const Graph& network) const {
        return onFloor() ? Sample{pose.pos, Vec3{1, 0, 0}.rotated(pose.yaw)} : network.sample(at);
    }
    bool rail() const { return rails().count(key) != 0; }
    bool strut() const { return isStrut(key); }
    bool bin() const { return key.starts_with("bin."); }
};

inline Pose summitPose(const Object& mountain) {
    return {mountain.pose.world(summitOffset(mountain.key)), mountain.pose.yaw};
}

struct Layout {
    std::map<Id, Object> objects;
    Id next = 1;
    bool open = false;
    const Object* get(Id id) const {
        const auto it = objects.find(id);
        return it == objects.end() || it->second.stored ? nullptr : &it->second;
    }
    Graph network(const std::set<Id>& exclude = {}) const;
    void splitGrandStations();
    std::vector<Id> adaptToRoom(const Room& room);
};

std::vector<uint8_t> encodeLayout(const Layout& state, const Graph& graph);
std::optional<Layout> decodeLayout(const std::vector<uint8_t>& data, const std::map<std::string, Item>& catalogue);

struct Hit {
    Id id = 0;
    Vec3 pos{};
    double distance = 1e6;
    double top = 0;
    bool shelf = false; // Hit the upper face of a fixed placement surface.
};

struct Proposal {
    Object object;
    bool valid = false;
    int connections = 0;
    std::string reason;
    double pitch = 0;
    bool alignedToTrack = false;
    bool seated = false;
    std::optional<Pose> joint;
    std::optional<Pose> platform; // A matching foot included in this strut placement.
    int seatOffset = 0;           // signed car positions from the picked vehicle in a train snapshot
};

// All edits go through this session, shared by the UE pawn, HUD and automation.
class Sandbox {
  public:
    explicit Sandbox(Room room = makeRoom());
    void tick(double seconds, Motion motion = {});
    void look(double yawDelta, double pitchDelta);
    void press(const std::string& key, bool ctrl = false, bool shift = false);
    Frame frame(double aspect) const;
    // Supply the previous frame from this same sandbox to reuse the room and railway.
    void updateFrame(Frame& out, double aspect) const;
    Camera camera() const;
    void enterBuildView(Camera eye) {
        if (!fly) {
            // A showcase can face away from the entrance. Keep the walk-in view.
            walkView = view;
        }
        watch = 0;
        fly = true;
        view = eye;
    }
    void notice(const std::string& message);
    bool menuOpen() const { return panel != Panel::None; }
    // Normalized viewport coordinates, independent of render resolution.
    void pointer(double x, double y, double aspect, bool click = false);
    bool typing() const { return panel == Panel::Catalogue; }
    int slot() const { return saveSlot; }
    void setSessionOnly(bool enabled) { sessionOnly = enabled; }
    unsigned editRevision() const { return edits; }
    void setSlot(int number) { saveSlot = std::clamp(number, 1, 9); }
    bool canPause() const { return !menuOpen() && !holding() && !watch && marked.empty(); }
    const std::set<Id>& selection() const { return marked; }
    std::vector<uint8_t> save() const { return encodeLayout(state, graph); }
    bool load(const std::vector<uint8_t>& bytes);
    const Layout& layout() const { return state; }
    const Graph& network() const { return graph; }
    const Proposal& preview() const { return ghost; }
    bool retrieve(const std::string& key, Id moving = 0);
    bool place();
    bool extend(bool flip = false);
    bool store(Id id);
    bool operate(Id id);
    bool takeCargo(Id id);
    bool togglePoints(Id id, int entry);
    bool releaseSummit(Id id);
    bool fitPlatforms(Id id);
    bool swapTurnout(Id id);
    bool couple(Id id);
    void undo(bool redo = false);
    Hit focus() const;

  private:
    enum class Panel { None, Catalogue, Context, Help };
    struct Caption {
        std::string name, detail;
    };
    static Caption describe(const Item& item);
    struct Option {
        std::string label, action;
        Id id = 0;
    };
    struct Bounds {
        Vec3 center, size;
    };
    Room room;
    std::map<std::string, Item> catalogue;
    std::map<std::string, std::vector<Shapes>> branches;
    std::map<std::string, Shapes> guarded;
    std::map<std::string, std::array<Shapes, 4>> bridgeModels;
    std::vector<Pose> struts;
    std::map<Id, unsigned> obstructedPiers;
    std::map<std::string, Bounds> bounds;
    Layout state;
    Graph graph;
    std::deque<Layout> history, future;
    unsigned revision = 1;
    unsigned edits = 0; // Committed player actions only, independent of mesh refreshes.
    Camera view;
    std::optional<Camera> walkView;
    Vec3 feet;
    bool fly = false, crouched = false, grid = false;
    double doorYaw = 0, openLimit = 0;
    Id selected = 0, lastTrack = 0;
    int buildPath = 0; // build selection only, independent of switch and train state
    int watch = 0, saveSlot = 1;
    static constexpr int driveChase = 3, driveCab = 4;
    bool driving() const { return watch == driveChase || watch == driveCab; }
    double driveSpeed = 0;
    bool startDriving(Id id);
    void driveTruck(double seconds, Motion motion);
    bool truckClear(const Object& truck) const;
    bool sessionOnly = false;
    Proposal ghost;
    std::string heldStrut; // Restore the chosen mould when the pointer leaves a divider.
    Id cargoSource = 0, cargoDestination = 0;
    bool classicHeights() const;
    bool aimCargo(const Hit& hit);
    bool deliverCargo(const Object& crate);
    std::set<Id> marked;
    Id pivot = 0; // Last plain click or first object in a multi-selection.
    std::map<std::string, Shapes> outlines;
    std::vector<Proposal> clipboard, moveSource, paste;
    // The live layout remains available to save/cancel while previewing a move.
    Graph remaining;
    bool lifted(Id id) const { return !moveSource.empty() && marked.contains(id); }
    const Graph& placementGraph() const { return moveSource.empty() ? graph : remaining; }
    void selectLine(Id id);
    void beginMove();
    std::vector<Proposal> snapshot(const std::set<Id>& ids, Id first, bool move) const;
    std::vector<Port> anchorPorts;
    double groupBase = 0;
    void beginGroup();
    double shelfBelow(Vec3 point) const;
    bool raiseLedgeItems(Layout& layout) const;
    void toggleMark(Id id);
    void clearMarks();
    void mark(Id id);
    void drawGuides(Frame& out) const;
    bool copySelection();
    void beginPaste();
    void projectPaste(Vec3 target, std::optional<Pose> aligned);
    void projectTrain(const std::vector<Proposal>& source, Vec3 target);
    void separateVehicles(const std::set<Id>& moved);
    bool commitPaste();
    bool storeMany(const std::set<Id>& ids);
    double spin = 0, raise = 0, reach = 0;
    Vec3 nudge;
    bool magnet = true, flipped = false;
    Panel panel = Panel::None;
    bool showMetricSupports = true;
    std::string filter, group, toast;
    double toastTime = 0;
    int row = 0;
    std::optional<HitRegion> hover;
    static constexpr int pageSize = 9, columns = 3;
    static constexpr std::array<const char*, 6> categories{"", "track", "trains", "structures", "room", "library"};
    void page(int step);
    void category(int index);
    std::vector<Option> options;
    bool holding() const { return !ghost.object.key.empty(); }
    Object* active(Id id);
    const Object* summitAt(Vec3 crest) const;
    const Shapes& shapes(const Object& object) const;
    Part part(const Object& object) const;
    bool greenRamp(const Object& object) const;
    void checkpoint();
    void rebuild(Id newTrack = 0);
    void refreshStruts(Id newTrack = 0);
    void faceUnderpass(Pose& pose, Id newTrack = 0) const;
    void clearHand();
    void movePlayer(double seconds, Motion motion);
    bool canStand(Vec3 base, double height, double angle) const;
    void animate(double seconds);
    struct TrainBody {
        Object* vehicle;
        Object* engine;
        Sample sample;
        Id next = 0;
    };
    void advanceTrains(double seconds, std::map<Id, TrainBody>& bodies);
    bool fitsRoom(const Object& candidate) const;
    bool intersects(const Object& candidate) const;
    std::optional<Pose> strutTarget(Id skip, std::optional<Pose>& joint) const;
    std::optional<Pose> strutTop(double range) const;
    void settleAbove(const Object& support, const std::set<Id>& exclude = {});
    Hit trace(Vec3 start, Vec3 direction, Id skip = 0, bool surface = false, bool ignoreStruts = false) const;
    void project();
    Proposal propose(Object candidate, bool exact) const;
    Proposal proposeVehicle(Object candidate, Cursor seat) const;
    bool commit(Proposal placement);
    bool occupied(Id track) const;
    bool setPoints(Object& piece, int branch, int entry = 0);
    bool linked(Id track, int port) const;
    bool continuesDownhill(const Object& ramp) const;
    void selectPath(const Object& track, int index);
    Object* engineFor(Id id);
    void menu(Panel mode, const std::string& category = "");
    void refreshOptions();
    void choose(int index);
    void panelInput(const std::string& key);
    void hud(Frame& out, double width, double height) const;
    void drawMenu(Frame& out, double width, double height) const;
};
} // namespace play
