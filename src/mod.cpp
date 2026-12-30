#include <windows.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "sdk/unchained.h"
#include "sdk/game.h"
#include "looks.h"

extern char* Unchained_Image;

namespace kids {
static const UnchainedApi* g_api;
static void* g_self;
static bool g_on;

template <class T>
struct List {
    T* data = nullptr;
    int num = 0, max = 0;
};

constexpr int kLeader = 0x598, kRagdoll = 0xae8;

struct Kid {
    int serial = 0;
    std::vector<void*> clothes, hidden;
    const wchar_t *face = nullptr, *eyes = nullptr;
    void* ragdoll = nullptr;
    void *hair = nullptr, *gore = nullptr;
    bool skip = false, told = false;
};
static std::map<int, Kid> g_kids;
static int g_dressed;

static char* Base() {
    static char* b = reinterpret_cast<char*>(GetModuleHandleW(nullptr));
    return Unchained_Image ? Unchained_Image : b;
}

template <class F>
static F Fn(uint32_t rva) {
    return reinterpret_cast<F>(Base() + rva);
}

static uint64_t Name(const char* s) {
    uint64_t n = 0;
    Fn<void* (*)(uint64_t*, const char*, int)>(off::FNameCtor)(&n, s, 1);
    return n;
}

static char* Item(int i) {
    char** chunks = At<char**>(Base(), off::ObjectChunks);
    if (!chunks || i < 0 || i >= At<int>(Base(), off::ObjectCount) || !chunks[i >> 16]) return nullptr;
    return chunks[i >> 16] + 0x18ull * (i & 0xffff);
}

static bool Living(void* o) {
    char* i = o ? Item(At<int>(o, off::ObjectIndex)) : nullptr;
    return i && At<void*>(i, 0) == o && !(At<int>(i, 8) & off::ObjectDead);
}

template <class P>
static bool Call(void* o, const char* name, P& params) {
    void* f = o ? Fn<void* (*)(void*, uint64_t)>(off::FindFunction)(o, Name(name)) : nullptr;
    if (f) (*reinterpret_cast<void (***)(void*, void*, void*)>(o))[off::VtProcessEvent / 8](o, f, &params);
    return f != nullptr;
}

static void* Load(const std::wstring& path) {
    static void* any = nullptr;
    if (!any) any = static_cast<char*>(At<void**>(Fn<void* (*)()>(off::MaterialClass)(), off::ClassChain)[0]) - off::ClassChain;
    std::wstring full = path;
    if (path.find(L'.') == path.npos) full += L"." + path.substr(path.rfind(L'/') + 1);
    return Fn<void* (*)(void*, void*, const wchar_t*, const wchar_t*, uint32_t, void*, bool, void*)>(off::StaticLoadObject)(
        any, nullptr, full.c_str(), nullptr, 0, nullptr, true, nullptr);
}

static void Free(void* p) {
    if (p) Fn<void (*)(void*)>(off::Free)(p);
}

static std::vector<void*> Parts(void* actor, const wchar_t* cls) {
    struct {
        void* cls;
        List<void*> out;
    } p{Load(cls), {}};
    std::vector<void*> r;
    if (p.cls && Call(actor, "K2_GetComponentsByClass", p)) r.assign(p.out.data, p.out.data + p.out.num);
    Free(p.out.data);
    return r;
}

static const wchar_t *kSkeletal = L"/Script/Engine.SkeletalMeshComponent", *kStatic = L"/Script/Engine.StaticMeshComponent";
static const std::wstring kChild = L"/Game/Characters/Zombies/Child/Male/Skeleton/SKEL_Zomb_CLD_M_01";
static const std::vector<const wchar_t*> kSkin{
    L"/Game/Environments/Materials/Legacy/Colors/Base/MI_ColorSwatch_Brown_A",
    L"/Game/Environments/Materials/Legacy/Colors/Base/MI_ColorSwatch_Brown_B",
    L"/Game/Environments/Materials/Legacy/Colors/Base/MI_ColorSwatch_Grey_A",
    L"/Game/Environments/Materials/Legacy/Colors/Base/MI_ColorSwatch_Grey_B",
    L"/Game/Environments/Materials/Tiling/Stone/Sandstone_Rough_01/MI_Sandstone_Rough_01",
};
static const wchar_t* kUnder =
    L"/Game/Environments/Materials/Tiling/Fabric/Fabric_Rough_Plaid_01/MI_Fabric_Rough_Plaid_01";

static void Material(void* mesh, int slot, void* m) {
    struct {
        int slot;
        void* m;
    } p{slot, m};
    if (m) Call(mesh, "SetMaterial", p);
}

static void Lead(void* part, void* body) {
    struct {
        void* body;
        bool force, tick;
    } p{body, true, false};
    Call(part, "SetLeaderPoseComponent", p);
}

static void Hidden(void* part, bool on) {
    bool p[2]{on, false};
    Call(part, "SetHiddenInGame", p);
    bool shadow[1]{!on};
    Call(part, "SetCastShadow", shadow);
    if (on) Call(part, "SetCastHiddenShadow", shadow);
}

static void Destroy(void* part) {
    void* p[1]{part};
    if (Living(part)) Call(part, "K2_DestroyComponent", p);
}

struct Mat {
    float m[4][4];
};
constexpr int kInverse = 0x4b8;
constexpr float kWide = 1.2f, kDeep = 1.14f, kTall = 1.08f;

static Mat Times(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j];
    return r;
}

static void Pivot(const Mat& inverse, float p[3]) {
    for (int k = 0; k < 3; ++k) {
        p[k] = 0;
        for (int j = 0; j < 3; ++j) p[k] -= inverse.m[3][j] * inverse.m[k][j];
    }
}

static std::vector<Mat> g_bones;

static void Reshape(void* mesh) {
    auto& all = At<List<Mat>>(mesh, kInverse);
    if (all.num != 74) return;
    const float* row = all.data[7].m[1];
    if (row[0] * row[0] + row[1] * row[1] + row[2] * row[2] > 1.1f) return;
    g_bones.assign(all.data, all.data + all.num);
    float p[3];
    Pivot(all.data[7], p);
    const float lean = 0.13f, eye = 6.7f;
    Mat s{{{kDeep, 0, 0, 0}, {0, kWide, 0, 0}, {lean, 0, kTall, 0}, {0, 0, 0, 1}}};
    s.m[3][0] = p[0] * (1 - kDeep) - lean * (p[2] + eye);
    s.m[3][1] = p[1] * (1 - kWide);
    s.m[3][2] = p[2] * (1 - kTall);
    for (int i : {7, 8, 9, 10, 11}) all.data[i] = Times(s, all.data[i]);
    for (int i = 1; i < 6; ++i)
        for (int r = 0; r < 4; ++r)
            for (int c = 1; c < 3; ++c) all.data[i].m[r][c] *= 0.86f;
}

static void Skull(void* bones) {
    static const uint64_t head = Name("SK_Head");
    auto& setups = At<List<char*>>(bones, 0x40);
    for (int i = 0; i < setups.num; ++i) {
        auto& capsules = At<List<char>>(setups.data[i], 0x58);
        if (At<uint64_t>(setups.data[i], 0x28) != head || capsules.num != 1) continue;
        float& radius = At<float>(capsules.data, 0x60);
        if (radius > 10.8f && radius < 10.9f) radius *= kWide;
    }
}

#pragma pack(push, 4)
struct Bone {
    uint64_t name;
    int parent;
};
#pragma pack(pop)
struct Bones {
    List<Bone> bones;
    List<char> pose;
};
constexpr uint32_t kSetRefPose = 0x3af0fb0;
constexpr int kRefPose = 0x6f8, kVtBones = 0x320;
constexpr float kGirth = 0.79f;

static Bones& Skeleton(void* mesh) {
    return *(*reinterpret_cast<Bones* (***)(void*)>(mesh))[kVtBones / 8](mesh);
}

static void Offset(const Mat& parent, const Mat& bone, float d[3]) {
    float p[3];
    Pivot(bone, p);
    for (int k = 0; k < 3; ++k) d[k] = p[0] * parent.m[0][k] + p[1] * parent.m[1][k] + p[2] * parent.m[2][k] + parent.m[3][k];
}

static void Slim(void* part, void* mesh, void* child) {
    static const uint8_t start[]{0x40, 0x55, 0x53, 0x57, 0x41, 0x55, 0x41, 0x56};
    char* set = Base() + kSetRefPose;
    if (memcmp(set, start, sizeof start)) return;
    Bones &from = Skeleton(mesh), &to = Skeleton(child);
    auto &old = At<List<Mat>>(mesh, kInverse);
    const auto& kid = g_bones;
    const int n = old.num;
    if (n != from.bones.num || int(kid.size()) != to.bones.num) return;
    for (int i = 0; i < n; ++i)
        if (from.bones.data[i].parent >= i || (i && from.bones.data[i].parent < 0)) return;
    Fn<void (*)(void*, void*)>(kSetRefPose)(part, &from.pose);
    auto* own = At<List<Mat>*>(part, kRefPose);
    if (!own || own->num != n) return;
    std::map<uint64_t, int> at;
    for (int i = 0; i < to.bones.num; ++i) at[to.bones.data[i].name] = i;
    std::vector<int> axis(n, 0);
    std::vector<float> along(n, kGirth), best(n, 0);
    std::vector<char> known(n, 0);
    for (int i = 1; i < n; ++i) {
        const int p = from.bones.data[i].parent;
        const auto a = at.find(from.bones.data[i].name), b = at.find(from.bones.data[p].name);
        if (a == at.end() || b == at.end()) continue;
        float d[3], e[3];
        Offset(old.data[p], old.data[i], d);
        Offset(kid[b->second], kid[a->second], e);
        const float was = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), is = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
        if (was < 3 || was <= best[p]) continue;
        best[p] = was;
        known[p] = 1;
        axis[p] = fabsf(d[1]) > fabsf(d[0]) ? 1 : 0;
        if (fabsf(d[2]) > fabsf(d[axis[p]])) axis[p] = 2;
        along[p] = std::clamp(is / was, 0.5f, 1.f);
    }
    for (int i = 0; i < n; ++i) {
        const int p = from.bones.data[i].parent;
        if (!known[i] && p >= 0) axis[i] = axis[p], along[i] = along[p];
        own->data[i] = old.data[i];
        for (int k = 0; k < 3; ++k)
            for (int r = 0; r < 4; ++r) own->data[i].m[r][k] *= k == axis[i] ? along[i] : kGirth;
    }
}

static void Hair(void* hair, void* body) {
    struct {
        void* mesh;
    } g{};
    Call(hair, "GetSkeletalMeshAsset", g);
    struct {
        uint64_t name;
        int at;
    } b{Name("SK_Head"), -1};
    Call(hair, "GetBoneIndex", b);
    if (!g.mesh) return;
    auto& all = At<List<Mat>>(g.mesh, kInverse);
    if (b.at < 0 || b.at >= all.num) return;
    const Mat& m = all.data[b.at];
    float p[3];
    Pivot(m, p);
    const float size[3]{kDeep, kWide, kTall};
    struct alignas(16) {
        double turn[4], at[4], scale[4];
        uint8_t rest[640];
    } t{};
    const float w = 1 + m.m[0][0] + m.m[1][1] + m.m[2][2];
    double q[4];
    if (w > 0.01f) {
        const double k = 0.5 / sqrt(w);
        q[0] = (m.m[1][2] - m.m[2][1]) * k, q[1] = (m.m[2][0] - m.m[0][2]) * k, q[2] = (m.m[0][1] - m.m[1][0]) * k, q[3] = 0.25 / k;
    } else {
        int i = m.m[1][1] > m.m[0][0] ? 1 : 0;
        if (m.m[2][2] > m.m[i][i]) i = 2;
        const int j = (i + 1) % 3, l = (i + 2) % 3;
        const double r = sqrt(m.m[i][i] - m.m[j][j] - m.m[l][l] + 1.0), k = 0.5 / r;
        q[i] = 0.5 * r, q[3] = (m.m[j][l] - m.m[l][j]) * k, q[j] = (m.m[i][j] + m.m[j][i]) * k, q[l] = (m.m[i][l] + m.m[l][i]) * k;
    }
    for (int i = 0; i < 4; ++i) t.turn[i] = q[i];
    for (int i = 0; i < 3; ++i) {
        t.scale[i] = size[i];
        t.at[i] = m.m[3][i];
        for (int k = 0; k < 3; ++k) t.at[i] += p[k] * (1 - size[k]) * m.m[k][i];
    }
    Lead(hair, nullptr);
    struct {
        void* to;
        uint64_t socket;
        uint8_t at, turn, scale;
        bool weld, ok;
    } a{body, Name("SK_Head"), 0, 0, 0, false, false};
    Call(hair, "K2_AttachToComponent", a);
    Call(hair, "K2_SetRelativeTransform", t);
}

static void* Wear(void* zombie, void* body, const std::wstring& path) {
    void* mesh = Load(path);
    if (!mesh) return nullptr;
    struct alignas(16) {
        void* cls;
        bool manual;
        alignas(16) double turn[4];
        double at[4], scale[4];
        bool later;
        void* out;
    } p{Load(kSkeletal), true, {0, 0, 0, 1}, {}, {1, 1, 1, 0}, false, nullptr};
    if (!Call(zombie, "AddComponentByClass", p) || !p.out) return nullptr;
    void* set[1]{mesh};
    Call(p.out, "SetSkeletalMeshAsset", set);
    struct {
        void* to;
        uint64_t socket;
        uint8_t at, turn, scale;
        bool weld, ok;
    } a{body, 0, 2, 2, 2, false, false};
    Call(p.out, "K2_AttachToComponent", a);
    uint8_t none[8]{};
    Call(p.out, "SetCollisionEnabled", none);
    return p.out;
}

template <class T>
static const T& Pick(const std::vector<T>& v) {
    return v[size_t(rand()) % v.size()];
}

static void Paint(void* part, const wchar_t* colour) {
    if (!colour) return;
    std::wstring path = colour, base = path.substr(path.rfind(L'/') + 1);
    base.resize(base.rfind(L"_CP"));
    std::string plain;
    for (wchar_t c : base) plain += char(c);
    const uint64_t want = Name(plain.c_str());
    for (int i = 0; i < 6; ++i) {
        struct {
            int slot;
            void* out;
        } g{i, nullptr};
        if (Call(part, "GetMaterial", g) && g.out && At<uint64_t>(g.out, off::ObjectName) == want)
            Material(part, i, Load(path));
    }
}

static bool Put(void* zombie, void* body, Kid& k, const Piece& p) {
    const size_t n = size_t(rand()) % (p.colours.size() + 1);
    for (const wchar_t* path : p.parts) {
        void* c = Wear(zombie, body, path);
        if (!c) return false;
        Paint(c, n ? p.colours[n - 1] : nullptr);
        k.clothes.push_back(c);
    }
    return true;
}

static bool Alone(void* zombie, void* body, Kid& k) {
    const auto shared = [&] {
        char* i = Item(At<int>(body, kLeader));
        return i && At<int>(body, kLeader + 4) && At<void*>(i, 0) && At<int>(i, off::ObjectSerial) == At<int>(body, kLeader + 4);
    };
    if (std::exchange(k.told, true)) return !shared();
    uint64_t tag = Name("Movement.StartingMovement");
    struct {
        void* zombie;
        List<uint64_t> tags, parents;
        bool replicate, ok;
    } p{zombie, {&tag, 1, 1}, {}, false, false};
    Call(Load(L"/Script/GameplayAbilities.Default__AbilitySystemBlueprintLibrary"), "AddLooseGameplayTags", p);
    return !shared();
}

static void Fit(void* part, void* body, void* child) {
    Lead(part, body);
    void* mesh[1]{};
    Call(part, "GetSkeletalMeshAsset", mesh);
    if (mesh[0]) Slim(part, mesh[0], child);
}

static void* Stump(void* zombie) {
    static const uint64_t names[]{Name("SKEL_CHR_DMG_Head_Destroyed_01_LODs"), Name("SKEL_CHR_DMG_Head_Half_01_LODs"),
                                  Name("SKEL_CHR_DMG_Head_Side_L_01_LODs"), Name("SKEL_CHR_DMG_Head_Side_R_01_LODs"),
                                  Name("CHR_DMG_Head_Small_01_LODs")};
    for (void* c : Parts(zombie, kSkeletal)) {
        void* mesh[1]{};
        Call(c, "GetSkeletalMeshAsset", mesh);
        if (mesh[0] && std::count(std::begin(names), std::end(names), At<uint64_t>(mesh[0], off::ObjectName))) return c;
    }
    return nullptr;
}

static void Undress(Kid& k) {
    for (void* c : k.clothes) Destroy(c);
    for (void* c : k.hidden)
        if (Living(c)) Hidden(c, false);
    k.clothes.clear();
    k.hidden.clear();
}

static void Dress(void* zombie, void* body, Kid& k) {
    if (k.clothes.empty()) {
        const bool top = rand() % 8;
        const bool ok = top ? Put(zombie, body, k, Pick(kTops)) && Put(zombie, body, k, Pick(kLegs))
                                   : Put(zombie, body, k, Pick(kSuits));
        if (!ok) {
            Undress(k);
            k.skip = true;
            g_api->log(g_self, "clothes missing");
            return;
        }
        Put(zombie, body, k, Pick(kFeet));
        k.hair = Wear(zombie, body, Pick(kHair));
        if (k.hair) k.clothes.push_back(k.hair);
        k.face = Pick(kSkin);
        k.eyes = Pick(kEyes);
        void* voice[1]{Load(L"/Game/WwiseAudio/Switches/Default_Work_Unit/ZombieGender/ZombieGender-Female")};
        if (voice[0])
            for (void* c : Parts(zombie, L"/Script/Kosovo.KAudioComponent")) Call(c, "SetSwitch", voice);
    }
    void* cloth = Load(kUnder);
    void* child[1]{Load(kChild)};
    if (!cloth || !child[0]) return;
    Reshape(child[0]);
    struct {
        uint64_t bone;
        double speed[3];
    } fall{Name("SK_Pelvis"), {}};
    bool limp[1]{};
    Call(body, "IsAnySimulatingPhysics", limp);
    if (limp[0]) Call(body, "GetPhysicsLinearVelocity", fall);
    Call(body, "SetSkeletalMeshAsset", child);
    if (void* bones = Load(kChild + L"_Physics")) {
        Skull(bones);
        void*& ragdoll = At<void*>(zombie, kRagdoll);
        if (!k.ragdoll) k.ragdoll = ragdoll;
        ragdoll = bones;
        struct {
            void* asset;
            bool again;
        } now{bones, true};
        Call(body, "SetPhysicsAsset", now);
    }
    Material(body, 0, Load(k.face));
    Material(body, 1, Load(k.eyes));
    Material(body, 2, cloth);
    Material(body, 3, cloth);
    bool shadow[1]{true};
    Call(body, "SetCastShadow", shadow);
    for (void* c : k.clothes) {
        Lead(c, nullptr);
        if (c != k.hair) Fit(c, body, child[0]);
    }
    if (k.hair) Hair(k.hair, body);
    if (limp[0]) {
        k.gore = Stump(zombie);
        if (k.gore) {
            struct {
                uint64_t bone;
                uint8_t physics;
            } head{Name("SK_Head"), 0};
            Call(body, "HideBoneByName", head);
            Hidden(k.hair, true);
            Fit(k.gore, body, child[0]);
        }
        Call(body, "SetAllBodiesSimulatePhysics", limp);
        struct {
            double speed[3];
            bool add;
        } push{{fall.speed[0], fall.speed[1], fall.speed[2]}, false};
        Call(body, "SetAllPhysicsLinearVelocity", push);
    }
}

static void Look(void* zombie) {
    const int index = At<int>(zombie, off::ObjectIndex);
    const int serial = At<int>(Item(index), off::ObjectSerial);
    auto it = g_kids.find(index);
    if (it != g_kids.end() && it->second.serial != serial && it->second.serial) {
        g_kids.erase(it);
        it = g_kids.end();
    }
    float most[2]{};
    if (!Call(At<void*>(zombie, off::HealthComponent), "GetMaxHealth", most)) return;
    void* body = At<void*>(zombie, off::CharacterMesh);
    if (!body) return;
    void* now[1]{};
    Call(body, "GetSkeletalMeshAsset", now);
    const bool child = now[0] && now[0] == Load(kChild);
    if (most[0] != 30.f && !child) {
        if (it != g_kids.end()) {
            Undress(it->second);
            if (it->second.ragdoll) At<void*>(zombie, kRagdoll) = it->second.ragdoll;
            g_kids.erase(it);
        }
        return;
    }
    if (it == g_kids.end() && ++g_dressed > 3) return;
    Kid& k = g_kids[index];
    k.serial = serial;
    if (k.skip || !Alone(zombie, body, k)) return;
    if (!child || k.clothes.empty()) Dress(zombie, body, k);
    if (k.clothes.empty()) return;
    for (const wchar_t* kind : {kSkeletal, kStatic})
        for (void* c : Parts(zombie, kind))
            if (c != body && c != k.gore && std::find(k.clothes.begin(), k.clothes.end(), c) == k.clothes.end()) {
                Hidden(c, true);
                if (std::find(k.hidden.begin(), k.hidden.end(), c) == k.hidden.end()) k.hidden.push_back(c);
            }
}

static void Tick() {
    g_dressed = 0;
    void* world = g_api->world();
    if (!world) return;
    struct {
        void *world, *cls;
        List<void*> out;
    } p{world, Load(L"/Script/Kosovo.KAICharacter"), {}};
    if (!p.cls || !Call(Load(L"/Script/Engine.Default__GameplayStatics"), "GetAllActorsOfClass", p)) return;
    for (int i = 0; i < p.out.num; ++i)
        if (Living(p.out.data[i])) Look(p.out.data[i]);
    Free(p.out.data);
}

bool Load(const UnchainedApi* api, void* self) {
    g_api = api;
    g_self = self;
    srand(GetTickCount());
    return true;
}

bool Event(int event, intptr_t) {
    if (event == UC_ENABLE || event == UC_DISABLE) g_on = event == UC_ENABLE;
    if (event == UC_LEVEL) g_kids.clear();
    if (event == UC_TICK && g_on) Tick();
    return false;
}
}

#include "sdk/native.h"
UNCHAINED_NATIVE(kids)
