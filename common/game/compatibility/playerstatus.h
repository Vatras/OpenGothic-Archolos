#pragma once

namespace Compatibility {
struct PlayerStatus {
  bool hasPlayer;
  bool hasView;
  bool desktop;
  bool finalBoards;

  template <class LoadState>
  constexpr bool visible(LoadState state) const {
    return (state == LoadState::Idle || state == LoadState::Finalize) && hasPlayer && hasView && !desktop &&
           !finalBoards;
    }
  };
  } // namespace Compatibility
