
# TYLD (**T**rans-D**y**namic **L**ink E**d**itor)
TYLD is a lightweight stacked system that was made as a DYLD with the difference that it supports all architectures at once using a very hyper dynamic userspace emulation layer that works on a call boundary. Meaning every thread on call dynamically gets a emulation instance, a exception server keeps the semantics right(the exception server is currently still in development as this is still a experimental project). What is attempted is to make also every architecture able to cross into eachothers code and interact with eachothers code calling into it and rely on it. Yes I am absolutely sane rn.
Currently arm64 and emex64 are supported, but only emex64 has a userspace emulator as the userspace emex64 emulator will defined the shape of how this will work. The design is also still in active development, it also supports native code execution.

### Todo
#### Linker
- [x] Complete the revamp(meaning to drop that stupid `KX` prefixes).
- [x] Add argv and argc passing by using a constructor in init.
- [x] Diagnostics (and `tlerror`).
- [ ] Make a proper `symtab` API like we used in ELF dynamic linker with the correct semantics.
- [ ] Add the posix compat API to the symtab.
- [ ] Add proper Handles support.
- [ ] `rpath` and `loader_path` support.
- [ ] Finding dependencies based on `rpath` and `loader_path`.
- [ ] Use DYLD to find other mach objects and fullfull the dependencies using DYLD info.
- [ ] `RTLD_NOLOAD` support.
- [ ] Add `tlclose`.
- [ ] Add `tlsym`.
- [ ] Add `tladdr`.
- [ ] Mirror DYLD image API just supply our data to it, merging both into one basically.
- [ ] Export tyapi as dyld api into the images loaded.
- [ ] Separate the Kext stuff from the normal userspace Mach stuff.
#### Userspace Call Emulator
- [ ] Userspace emulator exception handling.
- [ ] Userspace emulator shall be able to call to do none tagged address calling crossover. (by receiving the userspace emulator exception and fixing the address up by using for example in emex64's case `e64b` by then asking tyld for the handle of the target addresses mach object if it is not inside our mach object and then we can easily jump to the correct arch by using `tyld_call` with a arbitary call frame.
