# VISE integration tests

Planned test group. No native Event Bus bridge exists yet.

Use a documented host test double for ABI boundary tests where possible. Keep runtime checks for plugin load/unload, event delivery, Luau storage and reload behavior separate. Test ABI version, host table size, optional function pointers and borrowed string-view lifetime.
