#include "client/physics/physics.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <optional>
#include <vector>

#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/IssueReporting.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

namespace nanommo {

namespace {

constexpr JPH::ObjectLayer kStill = 0;
constexpr JPH::ObjectLayer kMoving = 1;
constexpr int kLayers = 2;

// Pairs of touching bodies, their contacts, and the bytes a step works in.
constexpr int kPairs = 1024;
constexpr int kContacts = 1024;
constexpr int kScratch = 1024 * 1024;

// In meters, for bones a few centimeters thick. A hull's corners are rounded
// by the first, and a point this far out of it is left out, for fewer faces.
constexpr float kRounded = 0.004f;
constexpr float kCoarse = 0.004f;
constexpr float kSlop = 0.004f;
// How far off the ground's heights can be.
constexpr float kLevel = 0.005f;
// In meters round a body, where what lay on it is woken.
constexpr float kTouching = 0.05f;

constexpr float kGrip = 0.9f;
constexpr float kFriction = 0.7f;
constexpr float kBounce = 0.25f;
constexpr float kDrag = 0.15f;
constexpr float kSpinDrag = 0.6f;
// In radians a second. A bone that lands on its end would turn four times as
// fast, which is further in a step than it is thick.
constexpr float kFastestSpin = 4.0f * JPH::JPH_PI;
// In meters under the ground, for the middle of a body that fell through it.
constexpr float kSunk = 0.01f;

// In seconds, the longest frame and the longest step.
constexpr float kLongest = 0.05f;
constexpr float kStep = 1.0f / 55.0f;

JPH::Vec3 To(const Vector3& v) { return {v.x, v.y, v.z}; }
JPH::Quat To(const Quaternion& q) {
  return JPH::Quat(q.x, q.y, q.z, q.w).Normalized();
}
Vector3 From(JPH::Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }

void Report(const char* format, ...) {
  char line[512];
  va_list args;
  va_start(args, format);
  std::vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  TraceLog(LOG_WARNING, "Jolt: %s", line);
}

#ifdef JPH_ENABLE_ASSERTS
bool Failed(const char* expression, const char* message, const char* file,
            JPH::uint line) {
  TraceLog(LOG_ERROR, "Jolt: %s:%u: %s %s", file, line, expression,
           message != nullptr ? message : "");
  return true;
}
#endif

void StartJolt() {
  static const bool started = [] {
    JPH::RegisterDefaultAllocator();
    JPH::Trace = Report;
    JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = Failed;)
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
    return true;
  }();
  static_cast<void>(started);
}

JPH::ShapeRefC GroundOf(const Terrain& terrain) {
  const int across = terrain.cells() + 1;
  std::vector<float> heights;
  heights.reserve(static_cast<std::size_t>(across) * across);
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      heights.push_back(terrain.Corner(i, j));
    }
  }
  // Jolt cuts a square in two along the same diagonal as Terrain::Height.
  JPH::HeightFieldShapeSettings settings(
      heights.data(), {-terrain.half_size(), 0.0f, -terrain.half_size()},
      {Terrain::kCell, 1.0f, Terrain::kCell}, static_cast<JPH::uint32>(across));
  settings.mBitsPerSample = settings.CalculateBitsPerSampleForError(kLevel);
  const JPH::ShapeSettings::ShapeResult ground = settings.Create();
  return ground.IsValid() ? ground.Get() : nullptr;
}

}  // namespace

struct Physics::World {
  World()
      : jobs(JPH::cMaxPhysicsJobs),
        phases(kLayers, kLayers),
        pairs(kLayers),
        scratch(kScratch) {
    phases.MapObjectToBroadPhaseLayer(kStill, JPH::BroadPhaseLayer(0));
    phases.MapObjectToBroadPhaseLayer(kMoving, JPH::BroadPhaseLayer(1));
    pairs.EnableCollision(kMoving, kStill);
    pairs.EnableCollision(kMoving, kMoving);
    meets = std::make_unique<JPH::ObjectVsBroadPhaseLayerFilterTable>(
        phases, kLayers, pairs, kLayers);
  }

  // The system goes before the layers it was made with.
  ~World() { system.reset(); }

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  // A step for a few dozen bodies is over before a second thread would have
  // woken, and a browser's page may have no threads to give.
  JPH::JobSystemSingleThreaded jobs;
  std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilterTable> meets;
  std::unique_ptr<JPH::PhysicsSystem> system;
  std::vector<JPH::ShapeRefC> shapes;
  JPH::BroadPhaseLayerInterfaceTable phases;
  JPH::ObjectLayerPairFilterTable pairs;
  JPH::TempAllocatorImplWithMallocFallback scratch;
};

Physics::Physics() {
  StartJolt();
  world_ = std::make_unique<World>();
}

Physics::~Physics() = default;

void Physics::set_land(const Terrain& terrain) {
  dropped_.clear();
  land_ = terrain;
  world_->system = std::make_unique<JPH::PhysicsSystem>();
  world_->system->Init(kMost + 1, 0, kPairs, kContacts, world_->phases,
                       *world_->meets, world_->pairs);
  JPH::PhysicsSettings settings = world_->system->GetPhysicsSettings();
  settings.mPenetrationSlop = kSlop;
  settings.mSpeculativeContactDistance = kSlop;
  world_->system->SetPhysicsSettings(settings);
  const JPH::ShapeRefC ground = GroundOf(terrain);
  if (ground == nullptr) {
    world_->system.reset();
    return;
  }
  JPH::BodyCreationSettings still(ground, JPH::RVec3::sZero(),
                                  JPH::Quat::sIdentity(),
                                  JPH::EMotionType::Static, kStill);
  still.mFriction = kGrip;
  world_->system->GetBodyInterface().CreateAndAddBody(
      still, JPH::EActivation::DontActivate);
}

std::optional<int> Physics::Shape(const std::vector<Vector3>& points) {
  JPH::Array<JPH::Vec3> corners;
  corners.reserve(points.size());
  for (const Vector3& point : points) {
    corners.push_back(To(point));
  }
  JPH::ConvexHullShapeSettings settings(corners, kRounded);
  settings.mHullTolerance = kCoarse;
  const JPH::ShapeSettings::ShapeResult hull = settings.Create();
  if (!hull.IsValid()) {
    return std::nullopt;
  }
  world_->shapes.push_back(hull.Get());
  return static_cast<int>(world_->shapes.size()) - 1;
}

void Physics::Forget() {
  while (!dropped_.empty()) {
    Remove(dropped_.back());
  }
  world_->shapes.clear();
}

std::optional<Physics::Id> Physics::Drop(const Fall& fall) {
  if (world_->system == nullptr || fall.shape < 0 ||
      fall.shape >= std::ssize(world_->shapes)) {
    return std::nullopt;
  }
  if (bodies() >= kMost) {
    Remove(dropped_.front());
  }
  JPH::BodyCreationSettings settings(world_->shapes[fall.shape],
                                     To(fall.from.at), To(fall.from.turn),
                                     JPH::EMotionType::Dynamic, kMoving);
  settings.mLinearVelocity = To(fall.velocity);
  settings.mAngularVelocity = To(fall.spin);
  settings.mFriction = kFriction;
  settings.mRestitution = kBounce;
  settings.mLinearDamping = kDrag;
  settings.mAngularDamping = kSpinDrag;
  settings.mMaxAngularVelocity = kFastestSpin;
  // A thin bone falls further in a step than it is thick.
  settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
  const JPH::BodyID id = world_->system->GetBodyInterface().CreateAndAddBody(
      settings, JPH::EActivation::Activate);
  if (id.IsInvalid()) {
    return std::nullopt;
  }
  dropped_.push_back(id.GetIndexAndSequenceNumber());
  return dropped_.back();
}

void Physics::Remove(Id id) {
  if (std::erase(dropped_, id) == 0) {
    return;
  }
  JPH::BodyInterface& bodies = world_->system->GetBodyInterface();
  const JPH::BodyID body(id);
  JPH::AABox room = bodies.GetTransformedShape(body).GetWorldSpaceBounds();
  room.ExpandBy(JPH::Vec3::sReplicate(kTouching));
  bodies.RemoveBody(body);
  bodies.DestroyBody(body);
  bodies.ActivateBodiesInAABox(room, {}, {});
}

std::optional<Placing> Physics::At(Id id) const {
  if (std::ranges::find(dropped_, id) == dropped_.end()) {
    return std::nullopt;
  }
  JPH::RVec3 at;
  JPH::Quat turn;
  world_->system->GetBodyInterface().GetPositionAndRotation(JPH::BodyID(id), at,
                                                            turn);
  return Placing{.at = From(at),
                 .turn = {turn.GetX(), turn.GetY(), turn.GetZ(), turn.GetW()}};
}

int Physics::awake() const {
  return world_->system != nullptr
             ? static_cast<int>(world_->system->GetNumActiveBodies(
                   JPH::EBodyType::RigidBody))
             : 0;
}

void Physics::Update(float seconds) {
  if (seconds <= 0.0f || awake() == 0) {
    return;
  }
  seconds = std::min(seconds, kLongest);
  const int steps = static_cast<int>(std::ceil(seconds / kStep));
  world_->system->Update(seconds, steps, &world_->scratch, &world_->jobs);
  steps_ += steps;
  if (!land_) {
    return;
  }
  // The ground holds what is over it, and a thin body can turn its middle
  // under it in a step.
  const Terrain& land = *land_;
  JPH::BodyInterface& bodies = world_->system->GetBodyInterface();
  for (const Id id : dropped_) {
    const JPH::BodyID body(id);
    if (!bodies.IsActive(body)) {
      continue;
    }
    const JPH::Vec3 middle(bodies.GetCenterOfMassPosition(body));
    const float ground = land.Height(middle.GetX(), middle.GetZ());
    if (middle.GetY() > ground - kSunk) {
      continue;
    }
    const JPH::AABox room =
        bodies.GetTransformedShape(body).GetWorldSpaceBounds();
    bodies.SetPosition(
        body,
        bodies.GetPosition(body) +
            JPH::Vec3(0.0f, ground + kSlop - room.mMin.GetY(), 0.0f),
        JPH::EActivation::Activate);
    bodies.SetLinearAndAngularVelocity(body, JPH::Vec3::sZero(),
                                       JPH::Vec3::sZero());
  }
}

}  // namespace nanommo
