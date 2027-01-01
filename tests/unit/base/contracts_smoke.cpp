#include "core/contracts/i_platform_mem.hpp"
#include "core/contracts/i_vfs_data.hpp"
#include "core/contracts/i_net_session.hpp"
#include "core/contracts/i_combat_world.hpp"
#include "core/contracts/i_rhi_gfx.hpp"
#include "core/contracts/i_vfx_particle.hpp"
#include "core/contracts/i_audio_video.hpp"
#include "core/contracts/i_ui_input.hpp"
int main() {
    static_assert(kritika::contract_version_major==1);
    static_assert(kritika::contract_version_minor==0);
    kritika::WorldSnapshotView snapshot{};
    return snapshot.entities.empty() ? 0 : 1;
}
