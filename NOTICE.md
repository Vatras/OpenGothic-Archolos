# Source provenance

- [Try/OpenGothic](https://github.com/Try/OpenGothic/tree/baa84ecf9faa069b89453da383d89997753433c0)
  is the upstream engine, based here on opengothic-v1.0.4259. Copyright (c)
  2019 Try. Its MIT notice is preserved in [LICENSE](LICENSE).
- [borsuczyna/OpenGothic-Android](https://github.com/borsuczyna/OpenGothic-Android/tree/8eb9b4ae6e8cd6acfe3f76b6af0b1540d53bd4e3)
  and its contributors provided compatibility code adapted from touch-ui,
  including dialogue guests, instance handles, AI synchronization, damage
  callbacks, NPC behavior and the sprite map display. That revision carries the same MIT notice.
- [GothicKit/ZenKit](https://github.com/GothicKit/ZenKit/tree/ddf27decd5eeb48ec715e6e66e5f5072c51d88ee)
  is pinned to its upstream revision. The patch adapts deferred script calls,
  runtime NPC fields and archive reading. See [the ZenKit notice](patches/ZenKit-LICENSE.md).
- The bundled edd-dbg sources are copyright Edd Dawson, 2012 and 2013.
  See the [Boost Software License 1.0](lib/edd-dbg/LICENSE_1_0.txt).
- The bundled miniz sources retain their [copyright and license](lib/miniz/LICENSE).
- Other dependencies retain their respective licenses. See [.gitmodules](.gitmodules)
  and the component directories. Review all linked dependencies and required
  notices before distributing compiled packages.

This fork grants no rights to Gothic or Archolos game content, trademarks or
third-party branding. Game data must be provided separately by the player.
