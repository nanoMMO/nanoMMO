#include "client/physics/physics.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <optional>
#include <span>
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

// Limits for lands, body pairs and contacts, and the scratch memory per step in
// bytes.
constexpr int kLands = 8;
constexpr int kPairs = 1024;
constexpr int kContacts = 1024;
constexpr int kScratch = 1024 * 1024;

// Convex radius, hull tolerance and penetration slop in meters, for bones a
// few centimeters thick.
constexpr float kRounded = 0.004f;
constexpr float kCoarse = 0.004f;
constexpr float kSlop = 0.004f;
// Largest error of the quantized heights.
constexpr float kLevel = 0.005f;
// Radius for waking the neighbors of a removed body.
constexpr float kTouching = 0.05f;

// In kg, for all bodies. By their volumes, the stones of a tower would press
// the thin rods through the ground.
constexpr float kWeight = 10.0f;
constexpr float kGrip = 0.9f;
constexpr float kFriction = 0.7f;
constexpr float kBounce = 0.25f;
constexpr float kDrag = 0.15f;
constexpr float kSpinDrag = 0.6f;
// rad/s. A bone landing on one end would spin four times as fast and tunnel
// through the ground within a step.
constexpr float kFastestSpin = 4.0f * JPH::JPH_PI;
// Meters below the ground before a body counts as tunneled.
constexpr float kSunk = 0.01f;

// Seconds. Longest frame and longest step.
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
  const int corners = terrain.cells() + 1;
  // CalculateBitsPerSampleForError() reads whole blocks.
  const auto block =
      static_cast<int>(JPH::HeightFieldShapeSettings().mBlockSize);
  const int across = (corners + block - 1) / block * block;
  std::vector<float> heights(static_cast<std::size_t>(across) * across,
                             JPH::HeightFieldShapeConstants::cNoCollisionValue);
  for (int j = 0; j < corners; ++j) {
    for (int i = 0; i < corners; ++i) {
      heights[(static_cast<std::size_t>(j) * across) + i] =
          terrain.Corner(i, j);
    }
  }
  // HeightFieldShape splits cells along the same diagonal as Terrain::Height().
  const Place corner = terrain.corner();
  JPH::HeightFieldShapeSettings settings(
      heights.data(), {corner.x, 0.0f, corner.z},
      {Terrain::kCell, 1.0f, Terrain::kCell}, static_cast<JPH::uint32>(across));
  settings.mBitsPerSample = settings.CalculateBitsPerSampleForError(kLevel);
  const JPH::ShapeSettings::ShapeResult ground = settings.Create();
  return ground.IsValid() ? ground.Get() : nullptr;
}

bool Same(const Terrain& a, const Terrain& b) {
  return a.seed() == b.seed() && a.middle().x == b.middle().x &&
         a.middle().z == b.middle().z;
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

  // PhysicsSystem refers to the layer tables, so destroy it first.
  ~World() { system.reset(); }

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  // A few dozen bodies step faster than a worker thread wakes up, and the web
  // build may have no threads.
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

void Physics::Start() {
  dropped_.clear();
  standing_.clear();
  drops_ = 0;
  world_->system = std::make_unique<JPH::PhysicsSystem>();
  world_->system->Init(kMost + kStands + kLands, 0, kPairs, kContacts,
                       world_->phases, *world_->meets, world_->pairs);
  JPH::PhysicsSettings settings = world_->system->GetPhysicsSettings();
  settings.mPenetrationSlop = kSlop;
  settings.mSpeculativeContactDistance = kSlop;
  world_->system->SetPhysicsSettings(settings);
}

bool Physics::set_lands(std::span<const Terrain* const> terrains) {
  const auto among = [&](const Land& land) {
    return std::ranges::any_of(terrains, [&](const Terrain* terrain) {
      return Same(*terrain, land.terrain);
    });
  };
  const bool stays = std::ranges::any_of(lands_, among);
  if (!stays) {
    lands_.clear();
    dropped_.clear();
    standing_.clear();
    world_->system.reset();
  }
  std::erase_if(lands_, [&](const Land& land) {
    if (among(land)) {
      return false;
    }
    JPH::BodyInterface& bodies = world_->system->GetBodyInterface();
    bodies.RemoveBody(JPH::BodyID(land.ground));
    bodies.DestroyBody(JPH::BodyID(land.ground));
    changed_ = true;
    return true;
  });
  for (const Terrain* terrain : terrains) {
    if (std::ssize(lands_) >= kLands ||
        std::ranges::any_of(lands_, [&](const Land& land) {
          return Same(*terrain, land.terrain);
        })) {
      continue;
    }
    const JPH::ShapeRefC ground = GroundOf(*terrain);
    if (ground == nullptr) {
      continue;
    }
    if (world_->system == nullptr) {
      Start();
    }
    JPH::BodyCreationSettings still(ground, JPH::RVec3::sZero(),
                                    JPH::Quat::sIdentity(),
                                    JPH::EMotionType::Static, kStill);
    still.mFriction = kGrip;
    const JPH::BodyID id = world_->system->GetBodyInterface().CreateAndAddBody(
        still, JPH::EActivation::DontActivate);
    changed_ = true;
    lands_.push_back(
        {.terrain = *terrain, .ground = id.GetIndexAndSequenceNumber()});
  }
  return stays;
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
  while (!standing_.empty()) {
    Remove(standing_.back());
  }
  world_->shapes.clear();
}

std::optional<Physics::Id> Physics::Drop(const Fall& fall) {
  if (world_->system == nullptr || fall.shape < 0 ||
      fall.shape >= std::ssize(world_->shapes) || drops_ >= kAtOnce) {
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
  settings.mOverrideMassProperties =
      JPH::EOverrideMassProperties::CalculateInertia;
  settings.mMassPropertiesOverride.mMass = kWeight;
  settings.mFriction = kFriction;
  settings.mRestitution = kBounce;
  settings.mLinearDamping = kDrag;
  settings.mAngularDamping = kSpinDrag;
  settings.mMaxAngularVelocity = kFastestSpin;
  // Continuous collision, for bones thinner than their fall in a step.
  settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
  const JPH::BodyID id = world_->system->GetBodyInterface().CreateAndAddBody(
      settings, JPH::EActivation::Activate);
  if (id.IsInvalid()) {
    return std::nullopt;
  }
  ++drops_;
  dropped_.push_back(id.GetIndexAndSequenceNumber());
  return dropped_.back();
}

std::optional<Physics::Id> Physics::Stand(int shape, const Placing& where) {
  if (world_->system == nullptr || shape < 0 ||
      shape >= std::ssize(world_->shapes) || std::ssize(standing_) >= kStands) {
    return std::nullopt;
  }
  JPH::BodyCreationSettings settings(world_->shapes[shape], To(where.at),
                                     To(where.turn), JPH::EMotionType::Static,
                                     kStill);
  settings.mFriction = kGrip;
  const JPH::BodyID id = world_->system->GetBodyInterface().CreateAndAddBody(
      settings, JPH::EActivation::DontActivate);
  if (id.IsInvalid()) {
    return std::nullopt;
  }
  changed_ = true;
  standing_.push_back(id.GetIndexAndSequenceNumber());
  return standing_.back();
}

void Physics::Remove(Id id) {
  if (std::erase(dropped_, id) + std::erase(standing_, id) == 0) {
    return;
  }
  JPH::BodyInterface& bodies = world_->system->GetBodyInterface();
  const JPH::BodyID body(id);
  JPH::AABox room = bodies.GetTransformedShape(body).GetWorldSpaceBounds();
  room.ExpandBy(JPH::Vec3::sReplicate(kTouching));
  bodies.RemoveBody(body);
  bodies.DestroyBody(body);
  changed_ = true;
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

float Physics::HeightAt(float x, float z) const {
  const auto outside = [&](const Land& land) {
    const Place middle = land.terrain.middle();
    return std::max(std::abs(x - middle.x), std::abs(z - middle.z)) -
           land.terrain.half_size();
  };
  return std::ranges::min_element(lands_, {}, outside)->terrain.Height(x, z);
}

void Physics::Update(float seconds) {
  if (seconds <= 0.0f || world_->system == nullptr) {
    return;
  }
  const bool sleeps = awake() == 0;
  if (sleeps && !changed_) {
    return;
  }
  changed_ = false;
  drops_ = 0;
  if (sleeps) {
    // For the nodes of the broad phase, see kAtOnce.
    world_->system->Update(kStep, 1, &world_->scratch, &world_->jobs);
    return;
  }
  seconds = std::min(seconds, kLongest);
  const int steps = static_cast<int>(std::ceil(seconds / kStep));
  world_->system->Update(seconds, steps, &world_->scratch, &world_->jobs);
  steps_ += steps;
  // The height field stops bodies from above only. Put back those whose center
  // of mass rotated below it.
  JPH::BodyInterface& bodies = world_->system->GetBodyInterface();
  for (const Id id : dropped_) {
    const JPH::BodyID body(id);
    if (!bodies.IsActive(body)) {
      continue;
    }
    const JPH::Vec3 middle(bodies.GetCenterOfMassPosition(body));
    const float ground = HeightAt(middle.GetX(), middle.GetZ());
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
