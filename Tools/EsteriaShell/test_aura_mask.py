"""Exercise the client aura mask methods with inline and expanded aura storage."""

import os
from pathlib import Path
import subprocess
import tempfile


def methods(source):
    result = []
    for signature in (
        "void CGUnit_C::UpdateAuraEffectMask()",
        "bool CGUnit_C::HasAuraEffect(",
    ):
        start = source.index(signature)
        result.append(source[start : source.index("\n}", start) + 2])
    return "\n".join(result)


HARNESS = r"""
#include <cstdint>
#include <cstring>
#include <cassert>
#include <climits>
struct AuraData { int m_spellId; uint8_t m_flags; };
struct SpellRec { int32_t m_effectAura[3]; };
struct DB {
    SpellRec record;
    bool GetRecord(int id, SpellRec* out) {
        if (id != 504711) return false;
        *out = record;
        return true;
    }
} g_spellDB;
struct Hooks { void OnUnitAuraEffectMaskUpdated(void*) {} } hooks;
auto* sExtensionMgr = &hooks;
struct CGUnit_C {
    struct {
        AuraData m_inline[16]{};
        struct { AuraData* m_data; uint32_t m_count; } m_dynamic{};
        uint32_t m_count = 0;
    } m_auras;
    uint8_t m_auraEffectMask[40]{};
    uint32_t capacity = 0;
    uint32_t delayedCount = 0;
    void* delayedData = nullptr;
    uint32_t GetAuraCount() const {
        return m_auras.m_count == UINT32_MAX ? m_auras.m_dynamic.m_count : m_auras.m_count;
    }
    AuraData* GetAura(uint32_t i) {
        return m_auras.m_count == UINT32_MAX ? m_auras.m_dynamic.m_data+i : m_auras.m_inline+i;
    }
    void UpdateAuraEffectMask();
    bool HasAuraEffect(int32_t) const;
};
"""
TEST = r"""
int main() {
    for (bool dynamic : {false,true}) {
        CGUnit_C unit;
        AuraData expanded[17]{};
        if (dynamic) {
            unit.m_auras.m_count=UINT32_MAX;
            unit.m_auras.m_dynamic={expanded,17};
        } else unit.m_auras.m_count=1;
        AuraData* aura=unit.GetAura(dynamic ? 16 : 0);
        *aura={504711,7};
        for (int type : {0, 1, 314, 319, 320, 354, 366, INT_MAX, -1, INT_MIN}) {
            g_spellDB.record={{type, 279, 39}};
            unit.UpdateAuraEffectMask();
            assert(unit.capacity==0 && unit.delayedCount==0 && unit.delayedData==nullptr);
            assert(unit.HasAuraEffect(type)==(type>=0));
            assert(unit.HasAuraEffect(279) && unit.HasAuraEffect(39));
        }
        g_spellDB.record={{354, 314, 319}};
        aura->m_flags=2;
        unit.UpdateAuraEffectMask();
        assert(!unit.HasAuraEffect(354) && unit.HasAuraEffect(314) && !unit.HasAuraEffect(319));
        aura->m_flags=0;
        unit.UpdateAuraEffectMask();
        assert(!unit.HasAuraEffect(314));
    }
}
"""


def main():
    root = Path(__file__).resolve().parents[2]
    source = (root / "WoW/Source/Object/ObjectClient/Unit_C.cpp").read_text(
        encoding="utf-8"
    )
    with tempfile.TemporaryDirectory() as tmp:
        test = Path(tmp) / "mask.cpp"
        test.write_text(
            "#include <initializer_list>\n" + HARNESS + methods(source) + TEST,
            encoding="utf-8",
        )
        binary = Path(tmp) / ("mask.exe" if os.name == "nt" else "mask")
        if os.name == "nt":
            cmd = [
                "cl",
                "/nologo",
                "/std:c++20",
                "/EHsc",
                "/O2",
                str(test),
                "/Fe:" + str(binary),
            ]
        else:
            cmd = [
                os.getenv("CXX", "c++"),
                "-std=c++20",
                "-O2",
                str(test),
                "-o",
                str(binary),
            ]
        subprocess.run(cmd, cwd=tmp, check=True)
        subprocess.run([str(binary)], cwd=tmp, check=True)
    print("Aura mask regression checks passed")


if __name__ == "__main__":
    main()
