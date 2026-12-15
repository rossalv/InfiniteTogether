#include "net/protocol.h"

#include <cmath>
#include <cstring>

namespace it::net::proto {
namespace {

class Writer {
 public:
  explicit Writer(Type t) {
    U32(kMagic);
    U8(static_cast<uint8_t>(t));
  }
  void U8(uint8_t v) { b_.push_back(v); }
  void I8(int8_t v) { b_.push_back(static_cast<uint8_t>(v)); }
  void U16(uint16_t v) { Raw(&v, 2); }
  void U32(uint32_t v) { Raw(&v, 4); }
  void I32(int32_t v) { Raw(&v, 4); }
  void F32(float v) { Raw(&v, 4); }
  void Str(const std::string& s) {
    const size_t n = s.size() < kMaxStr ? s.size() : kMaxStr;
    U8(static_cast<uint8_t>(n));
    b_.insert(b_.end(), s.begin(), s.begin() + static_cast<ptrdiff_t>(n));
  }
  std::vector<uint8_t> Take() { return std::move(b_); }

 private:
  void Raw(const void* p, size_t n) {  // x86 is little-endian, matching the wire
    const auto* c = static_cast<const uint8_t*>(p);
    b_.insert(b_.end(), c, c + n);
  }
  std::vector<uint8_t> b_;
};

class Reader {
 public:
  Reader(const uint8_t* d, size_t n) : d_(d), n_(n) {}
  bool U8(uint8_t& v) { return Raw(&v, 1); }
  bool I8(int8_t& v) { return Raw(&v, 1); }
  bool U16(uint16_t& v) { return Raw(&v, 2); }
  bool U32(uint32_t& v) { return Raw(&v, 4); }
  bool I32(int32_t& v) { return Raw(&v, 4); }
  bool F32(float& v) { return Raw(&v, 4) && std::isfinite(v); }
  bool Str(std::string& s) {
    uint8_t n;
    if (!U8(n) || n > kMaxStr || n_ - p_ < n) return false;
    s.assign(reinterpret_cast<const char*>(d_ + p_), n);
    p_ += n;
    for (char& c : s)
      if (c < 0x20 || c > 0x7E) c = '?';
    return true;
  }
  bool Header(Type want) {
    uint32_t magic;
    uint8_t type;
    return U32(magic) && magic == kMagic && U8(type) && type == static_cast<uint8_t>(want);
  }
  bool Done() const { return p_ == n_; }

 private:
  bool Raw(void* out, size_t n) {
    if (n_ - p_ < n) return false;
    std::memcpy(out, d_ + p_, n);
    p_ += n;
    return true;
  }
  const uint8_t* d_;
  size_t n_, p_ = 0;
};

// Packet header: u32 magic + u8 type. Batched packets add u32 time_ms + u8 count.
constexpr size_t kHeaderBytes = 4 + 1;
constexpr size_t kBatchHeaderBytes = kHeaderBytes + 4 + 1;
// Gait: u8 flags, u8 pedal, u8 move, u8 intent.
constexpr size_t kGaitBytes = 4;
// EnemyEntry: u16 id, 3 x f32 loc, i32 yaw, 3 x f32 vel, f32 health, f32 shield, u8 flags,
// u32 last_hit_seq, Gait, i8 section.
constexpr size_t kEnemyEntryBytes = 2 + 3 * 4 + 4 + 3 * 4 + 4 + 4 + 1 + 4 + kGaitBytes + 1;
// OwnedEntry: u16 id, 3 x f32 loc, i32 yaw, 3 x f32 vel, u8 flags, Gait, i8 section.
constexpr size_t kOwnedEntryBytes = 2 + 3 * 4 + 4 + 3 * 4 + 1 + kGaitBytes + 1;
static_assert(kEnemyEntryBytes == kEnemyEntryWireBytes && kOwnedEntryBytes == kOwnedEntryWireBytes,
              "protocol.h's entry sizes are out of date");
// A full batch must fit in one ENet packet without fragmenting (MTU ~1200 B of payload).
static_assert(kBatchHeaderBytes + kMaxEnemiesPerPacket * kEnemyEntryBytes < 1200,
              "full EnemyStates packet exceeds 1200 bytes");
static_assert(kBatchHeaderBytes + kMaxEnemiesPerPacket * kOwnedEntryBytes < 1200,
              "full OwnedStates packet exceeds 1200 bytes");
static_assert(kMaxEnemiesPerPacket <= 255, "count is a u8 on the wire");

void PutGait(Writer& w, const Gait& g, int8_t section) {
  w.U8(g.flags);
  w.U8(g.pedal);
  w.U8(g.move);
  w.U8(g.intent);
  w.I8(section);
}

// Unknown flag bits and sections below -1 are malformed.
bool GetGait(Reader& r, Gait& g, int8_t& section) {
  return r.U8(g.flags) && (g.flags & ~kGaitKnownFlags) == 0 && r.U8(g.pedal) && r.U8(g.move) &&
         r.U8(g.intent) && r.I8(section) && section >= -1;
}

}  // namespace

std::vector<uint8_t> Encode(const Hello& m) {
  Writer w(Type::Hello);
  w.U16(m.version);
  w.Str(m.mod_version);
  w.Str(m.exe_hash);
  return w.Take();
}

std::vector<uint8_t> Encode(const Reject& m) {
  Writer w(Type::Reject);
  w.Str(m.reason);
  return w.Take();
}

std::vector<uint8_t> Encode(const State& m) {
  Writer w(Type::State);
  w.U32(m.seq);
  w.U8(m.has_pawn ? 1 : 0);
  w.Str(m.map);
  w.Str(m.base);
  w.I32(m.section);
  w.U32(m.time_ms);
  for (float f : m.loc) w.F32(f);
  for (int32_t r : m.rot) w.I32(r);
  w.F32(m.health);
  w.F32(m.health_max);
  w.U8(m.physics);
  w.U8(m.move);
  // Protocol 11: the rail spot, only with a rail.
  w.Str(m.rail);
  if (!m.rail.empty()) {
    w.F32(m.rail_dist);
    w.F32(m.rail_speed);
    w.I8(m.rail_section);
    for (float f : m.rail_point) w.F32(f);
  }
  return w.Take();
}

std::optional<Type> PeekType(const uint8_t* data, size_t size) {
  Reader r(data, size);
  uint32_t magic;
  uint8_t type;
  if (!r.U32(magic) || magic != kMagic || !r.U8(type)) return std::nullopt;
  if (type < 1 || type > kLastType) return std::nullopt;
  return static_cast<Type>(type);
}

bool Decode(const uint8_t* data, size_t size, Hello& out) {
  Reader r(data, size);
  return r.Header(Type::Hello) && r.U16(out.version) && r.Str(out.mod_version) &&
         r.Str(out.exe_hash) && r.Done();
}

bool Decode(const uint8_t* data, size_t size, Reject& out) {
  Reader r(data, size);
  return r.Header(Type::Reject) && r.Str(out.reason) && r.Done();
}

bool Decode(const uint8_t* data, size_t size, State& out) {
  Reader r(data, size);
  uint8_t has_pawn;
  if (!r.Header(Type::State) || !r.U32(out.seq) || !r.U8(has_pawn) || has_pawn > 1 ||
      !r.Str(out.map) || !r.Str(out.base) || !r.I32(out.section) || !r.U32(out.time_ms))
    return false;
  out.has_pawn = has_pawn == 1;
  for (float& f : out.loc)
    if (!r.F32(f)) return false;
  for (int32_t& v : out.rot)
    if (!r.I32(v)) return false;
  if (!r.F32(out.health) || !r.F32(out.health_max) || !r.U8(out.physics) || !r.U8(out.move) ||
      (out.move & ~kMoveKnownFlags) != 0 || !r.Str(out.rail))
    return false;
  if (!out.rail.empty()) {
    if (!r.F32(out.rail_dist) || !r.F32(out.rail_speed) || !r.I8(out.rail_section) || out.rail_section < -1)
      return false;
    for (float& f : out.rail_point)
      if (!r.F32(f)) return false;
  }
  return r.Done();
}

// ---- Protocol 11: possession on the joiner's game, turrets ------------------------------------

std::vector<uint8_t> Encode(const EnemyAct& m) {
  Writer w(Type::EnemyAct);
  w.U8(static_cast<uint8_t>(m.kind));
  w.U16(m.id);
  w.U32(m.time_ms);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, EnemyAct& out) {
  Reader r(data, size);
  uint8_t kind;
  if (!r.Header(Type::EnemyAct) || !r.U8(kind) || kind < 1 || kind > kLastEnemyActKind || !r.U16(out.id) ||
      out.id == 0 || !r.U32(out.time_ms))
    return false;
  out.kind = static_cast<EnemyActKind>(kind);
  return r.Done();
}

std::vector<uint8_t> Encode(const Turret& m) {
  Writer w(Type::Turret);
  w.Str(m.path);
  w.U32(m.life);
  w.F32(m.damage);
  w.F32(m.health);
  w.F32(m.health_max);
  w.U8(m.flags);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Turret& out) {
  Reader r(data, size);
  return r.Header(Type::Turret) && r.Str(out.path) && !out.path.empty() && r.U32(out.life) && r.F32(out.damage) &&
         out.damage >= 0 && r.F32(out.health) && r.F32(out.health_max) && out.health_max >= 0 && r.U8(out.flags) &&
         (out.flags & ~kTurretKnownFlags) == 0 && r.Done();
}

// ---- Protocol 9: the link, the roster, Elizabeth ---------------------------------------------

std::vector<uint8_t> Encode(const Link& m) {
  Writer w(Type::Link);
  w.U32(m.link);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Link& out) {
  Reader r(data, size);
  return r.Header(Type::Link) && r.U32(out.link) && r.Done();
}

std::vector<uint8_t> Encode(const Roster& m) {
  Writer w(Type::Roster);
  w.U8(m.flags);
  w.U16(m.epoch);
  const size_t n = m.ids.size() < kMaxRosterIds ? m.ids.size() : kMaxRosterIds;
  w.U8(static_cast<uint8_t>(n));
  for (size_t i = 0; i < n; ++i) w.U16(m.ids[i]);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Roster& out) {
  Reader r(data, size);
  uint8_t n;
  if (!r.Header(Type::Roster) || !r.U8(out.flags) || (out.flags & ~kRosterKnownFlags) != 0 ||
      !r.U16(out.epoch) || !r.U8(n) || n > kMaxRosterIds)
    return false;
  out.ids.resize(n);
  for (uint16_t& id : out.ids)
    if (!r.U16(id) || id == 0) return false;  // 0 means "none" everywhere
  return r.Done();
}

std::vector<uint8_t> Encode(const Companion& m) {
  Writer w(Type::Companion);
  w.U32(m.time_ms);
  w.U8(m.flags);
  w.I8(m.section);
  for (float f : m.loc) w.F32(f);
  w.I32(m.yaw);
  for (float f : m.vel) w.F32(f);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Companion& out) {
  Reader r(data, size);
  if (!r.Header(Type::Companion) || !r.U32(out.time_ms) || !r.U8(out.flags) ||
      (out.flags & ~kCompanionKnownFlags) != 0 || !r.I8(out.section) || out.section < -1)
    return false;
  for (float& f : out.loc)
    if (!r.F32(f)) return false;
  if (!r.I32(out.yaw)) return false;
  for (float& f : out.vel)
    if (!r.F32(f)) return false;
  return r.Done();
}

std::vector<uint8_t> Encode(const Toss& m) {
  Writer w(Type::Toss);
  w.U32(m.seq);
  w.U8(static_cast<uint8_t>(m.kind));
  w.U8(static_cast<uint8_t>(m.stage));
  w.I32(m.amount);
  w.U32(m.time_ms);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Toss& out) {
  Reader r(data, size);
  uint8_t kind, stage;
  if (!r.Header(Type::Toss) || !r.U32(out.seq) || !r.U8(kind) || kind > kLastTossKind || !r.U8(stage) ||
      stage < 1 || stage > kLastTossStage || !r.I32(out.amount) || out.amount < 0 || !r.U32(out.time_ms))
    return false;
  out.kind = static_cast<TossKind>(kind);
  out.stage = static_cast<TossStage>(stage);
  return r.Done();
}

// ---- Phase 5 combat ---------------------------------------------------------------------

std::vector<uint8_t> Encode(const EnemySpawn& m) {
  Writer w(Type::EnemySpawn);
  w.U16(m.id);
  w.Str(m.archetype);
  w.U16(m.order);
  w.I32(m.section);
  for (float f : m.loc) w.F32(f);
  w.I32(m.yaw);
  w.F32(m.health_max);
  w.Str(m.spawner);
  w.Str(m.level);
  w.U16(m.rank);
  w.U8(m.faction);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, EnemySpawn& out) {
  Reader r(data, size);
  if (!r.Header(Type::EnemySpawn) || !r.U16(out.id) || !r.Str(out.archetype) || !r.U16(out.order) ||
      !r.I32(out.section))
    return false;
  for (float& f : out.loc)
    if (!r.F32(f)) return false;
  return r.I32(out.yaw) && r.F32(out.health_max) && r.Str(out.spawner) && r.Str(out.level) && r.U16(out.rank) &&
         r.U8(out.faction) && r.Done();
}

std::vector<uint8_t> Encode(const EnemyStates& m) {
  Writer w(Type::EnemyStates);
  w.U32(m.time_ms);
  const size_t n = m.enemies.size() < kMaxEnemiesPerPacket ? m.enemies.size() : kMaxEnemiesPerPacket;
  w.U8(static_cast<uint8_t>(n));
  for (size_t i = 0; i < n; ++i) {
    const EnemyEntry& e = m.enemies[i];
    w.U16(e.id);
    for (float f : e.loc) w.F32(f);
    w.I32(e.yaw);
    for (float f : e.vel) w.F32(f);
    w.F32(e.health);
    w.F32(e.shield);
    w.U8(e.flags);
    w.U32(e.last_hit_seq);
    PutGait(w, e.gait, e.section);
  }
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, EnemyStates& out) {
  Reader r(data, size);
  uint8_t n;
  if (!r.Header(Type::EnemyStates) || !r.U32(out.time_ms) || !r.U8(n) || n > kMaxEnemiesPerPacket)
    return false;
  out.enemies.resize(n);
  for (EnemyEntry& e : out.enemies) {
    if (!r.U16(e.id)) return false;
    for (float& f : e.loc)
      if (!r.F32(f)) return false;
    if (!r.I32(e.yaw)) return false;
    for (float& f : e.vel)
      if (!r.F32(f)) return false;
    if (!r.F32(e.health) || !r.F32(e.shield) || !r.U8(e.flags) || (e.flags & ~kEnemyKnownFlags) != 0 ||
        !r.U32(e.last_hit_seq) || !GetGait(r, e.gait, e.section))
      return false;
  }
  return r.Done();
}

std::vector<uint8_t> Encode(const EnemyDeath& m) {
  Writer w(Type::EnemyDeath);
  w.U16(m.id);
  w.U8(m.killer);
  w.Str(m.damage_type);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, EnemyDeath& out) {
  Reader r(data, size);
  return r.Header(Type::EnemyDeath) && r.U16(out.id) && r.U8(out.killer) && out.killer <= 2 &&
         r.Str(out.damage_type) && r.Done();
}

std::vector<uint8_t> Encode(const WaveState& m) {
  Writer w(Type::WaveState);
  w.Str(m.arena);
  w.I32(m.wave);
  w.U8(m.phase);
  w.I32(m.enemies_left);
  w.U8(static_cast<uint8_t>((m.game_known ? 1 : 0) | (m.game_active ? 2 : 0)));
  w.I32(m.game_wave);
  w.I32(m.game_waves);
  w.I32(m.game_left);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, WaveState& out) {
  Reader r(data, size);
  uint8_t game = 0;
  if (!r.Header(Type::WaveState) || !r.Str(out.arena) || !r.I32(out.wave) || !r.U8(out.phase) ||
      out.phase > 2 || !r.I32(out.enemies_left) || !r.U8(game) || game > 3 || !r.I32(out.game_wave) ||
      !r.I32(out.game_waves) || !r.I32(out.game_left) || !r.Done())
    return false;
  out.game_known = (game & 1) != 0;
  out.game_active = (game & 2) != 0;
  return true;
}

std::vector<uint8_t> Encode(const Fire& m) {
  Writer w(Type::Fire);
  w.U32(m.time_ms);
  w.Str(m.weapon);
  w.U8(m.mode);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Fire& out) {
  Reader r(data, size);
  return r.Header(Type::Fire) && r.U32(out.time_ms) && r.Str(out.weapon) && r.U8(out.mode) &&
         r.Done();
}

std::vector<uint8_t> Encode(const Hit& m) {
  Writer w(Type::Hit);
  w.U32(m.seq);
  w.U16(m.id);
  w.F32(m.health_damage);
  w.F32(m.shield_damage);
  w.U8(m.flags);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Hit& out) {
  Reader r(data, size);
  // Damage must be finite (F32 checks) and not negative: a "hit" never heals.
  return r.Header(Type::Hit) && r.U32(out.seq) && r.U16(out.id) && r.F32(out.health_damage) &&
         out.health_damage >= 0 && r.F32(out.shield_damage) && out.shield_damage >= 0 &&
         r.U8(out.flags) && r.Done();
}

// ---- Phase 6 (protocol 5) -----------------------------------------------------------------

std::vector<uint8_t> Encode(const OwnedStates& m) {
  Writer w(Type::OwnedStates);
  w.U32(m.time_ms);
  const size_t n = m.enemies.size() < kMaxEnemiesPerPacket ? m.enemies.size() : kMaxEnemiesPerPacket;
  w.U8(static_cast<uint8_t>(n));
  for (size_t i = 0; i < n; ++i) {
    const OwnedEntry& e = m.enemies[i];
    w.U16(e.id);
    for (float f : e.loc) w.F32(f);
    w.I32(e.yaw);
    for (float f : e.vel) w.F32(f);
    w.U8(e.flags);
    PutGait(w, e.gait, e.section);
  }
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, OwnedStates& out) {
  Reader r(data, size);
  uint8_t n;
  if (!r.Header(Type::OwnedStates) || !r.U32(out.time_ms) || !r.U8(n) || n > kMaxEnemiesPerPacket)
    return false;
  out.enemies.resize(n);
  for (OwnedEntry& e : out.enemies) {
    if (!r.U16(e.id)) return false;
    for (float& f : e.loc)
      if (!r.F32(f)) return false;
    if (!r.I32(e.yaw)) return false;
    for (float& f : e.vel)
      if (!r.F32(f)) return false;
    if (!r.U8(e.flags) || (e.flags & ~kOwnedKnownFlags) != 0 || !GetGait(r, e.gait, e.section)) return false;
  }
  return r.Done();
}

std::vector<uint8_t> Encode(const PlayerEvent& m) {
  Writer w(Type::PlayerEvent);
  w.U8(static_cast<uint8_t>(m.kind));
  w.I32(m.wave);
  w.Str(m.map);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, PlayerEvent& out) {
  Reader r(data, size);
  uint8_t kind;
  if (!r.Header(Type::PlayerEvent) || !r.U8(kind) || kind < 1 || kind > kLastPlayerEventKind)
    return false;
  out.kind = static_cast<PlayerEventKind>(kind);
  return r.I32(out.wave) && r.Str(out.map) && r.Done();
}

// ---- Protocol 8: the players ----------------------------------------------------------------
std::vector<uint8_t> Encode(const Action& m) {
  Writer w(Type::Action);
  w.U8(static_cast<uint8_t>(m.kind));
  w.U8(m.hand);
  w.U8(m.flags);
  w.U32(m.time_ms);
  w.Str(m.weapon);
  w.I8(m.section);
  for (float f : m.end) w.F32(f);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Action& out) {
  Reader r(data, size);
  uint8_t kind = 0;
  if (!r.Header(Type::Action) || !r.U8(kind) || kind < 1 || kind > kLastActionKind || !r.U8(out.hand) ||
      out.hand > kLastHand || !r.U8(out.flags) || (out.flags & ~kActionKnownFlags) || !r.U32(out.time_ms) ||
      !r.Str(out.weapon) || !r.I8(out.section) || out.section < -1)
    return false;
  for (float& f : out.end)
    if (!r.F32(f)) return false;
  out.kind = static_cast<ActionKind>(kind);
  return r.Done();
}

std::vector<uint8_t> Encode(const Money& m) {
  Writer w(Type::Money);
  w.U32(m.seq);
  w.U8(m.mode);
  w.I32(m.delta);
  w.I32(m.balance);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Money& out) {
  Reader r(data, size);
  return r.Header(Type::Money) && r.U32(out.seq) && r.U8(out.mode) && out.mode <= kLastMoneyMode &&
         r.I32(out.delta) && r.I32(out.balance) && out.balance >= -1 && r.Done();
}

std::vector<uint8_t> Encode(const Player& m) {
  Writer w(Type::Player);
  w.Str(m.name.size() > kMaxPlayerName ? m.name.substr(0, kMaxPlayerName) : m.name);
  w.U8(static_cast<uint8_t>(m.flags & kPlayerFlagsMask));
  return w.Take();
}
bool Decode(const uint8_t* data, size_t size, Player& out) {
  Reader r(data, size);
  if (!r.Header(Type::Player) || !r.Str(out.name) || out.name.size() > kMaxPlayerName || !r.U8(out.flags) ||
      (out.flags & ~kPlayerFlagsMask))
    return false;
  return r.Done();
}

std::vector<uint8_t> Encode(const Place& m) {
  Writer w(Type::Place);
  w.U8(static_cast<uint8_t>(m.kind));
  w.Str(m.arena);
  w.I32(m.wave);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Place& out) {
  Reader r(data, size);
  uint8_t kind = 0;
  if (!r.Header(Type::Place) || !r.U8(kind) || kind > kLastPlaceKind || !r.Str(out.arena) || !r.I32(out.wave) ||
      out.wave < 0)
    return false;
  out.kind = static_cast<PlaceKind>(kind);
  return r.Done();
}

std::vector<uint8_t> Encode(const Lobby& m) {
  Writer w(Type::Lobby);
  w.U8(static_cast<uint8_t>(m.kind));
  w.Str(m.arena);
  w.Str(m.target);
  w.I8(m.section);
  for (float f : m.loc) w.F32(f);
  w.I32(m.pitch);
  w.I32(m.yaw);
  w.I32(m.wave);
  return w.Take();
}

bool Decode(const uint8_t* data, size_t size, Lobby& out) {
  Reader r(data, size);
  uint8_t kind = 0;
  if (!r.Header(Type::Lobby) || !r.U8(kind) || kind < 1 || kind > kLastLobbyKind || !r.Str(out.arena) ||
      !r.Str(out.target) || !r.I8(out.section) || out.section < -1)
    return false;
  for (float& f : out.loc)
    if (!r.F32(f)) return false;
  if (!r.I32(out.pitch) || !r.I32(out.yaw) || !r.I32(out.wave) || out.wave < 0 || out.wave > kMaxLobbyWave)
    return false;
  out.kind = static_cast<LobbyKind>(kind);
  return r.Done();
}

}  // namespace it::net::proto
