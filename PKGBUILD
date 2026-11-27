# Maintainer: nesktf <nesktf@proton.me>
pkgname=switch-libluajit
_commit=8e6520a7aecd0517e792b359afbbfd7274791f5f
pkgver=2.1.1781602682
pkgrel=1
pkgdesc="Just-In-Time Compiler for Lua 5.1 (Nintendo Switch port)"
arch=('any')
license=('MIT')
url="https://luajit.org/"
options=(!strip libtool staticlibs)

source=(
  "luajit::git+https://luajit.org/git/luajit.git#commit=${_commit}"
  "switch-libluajit.patch"
)
sha256sums=(
  'SKIP'
  'b6bf09afa9874612be72c1e661c246086ce354bc8871919214b4f6700756ec87'
)

makedepends=('devkitA64' 'switch-pkg-config' 'dkp-toolchain-vars' 'git')
groups=('switch-portlibs')

pkgver() {
  cd "${srcdir}/luajit"
  printf "2.1.%s" "$(git show -s --format=%ct HEAD)"
}

prepare() {
  cd "${srcdir}/luajit"
  patch -Np1 -i "${srcdir}/switch-libluajit.patch"
}

build() {
  [ -f /opt/devkitpro/switchvars.sh ] && source /opt/devkitpro/switchvars.sh
  export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"

  make -C "${srcdir}/luajit/src" \
    DEVKITPRO="${DEVKITPRO}" \
    TARGET_SYS=Switch \
    LJCORE_O=ljamalg.o \
    libluajit.a
}

package() {
  [ -f /opt/devkitpro/switchvars.sh ] && source /opt/devkitpro/switchvars.sh
  export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
  export PORTLIBS_PREFIX="${PORTLIBS_PREFIX:-${DEVKITPRO}/portlibs/switch}"

  cd "${srcdir}/luajit"

  local relver
  relver="$(cat src/luajit_relver.txt)"

  install -dm 755 "${pkgdir}${PORTLIBS_PREFIX}/include/luajit-2.1"
  install -m 644 \
    src/lua.h src/luaconf.h src/lualib.h src/lauxlib.h src/luajit.h src/lua.hpp \
    "${pkgdir}${PORTLIBS_PREFIX}/include/luajit-2.1"

  install -dm 755 "${pkgdir}${PORTLIBS_PREFIX}/lib/pkgconfig"
  install -m 644 src/libluajit.a "${pkgdir}${PORTLIBS_PREFIX}/lib/libluajit-5.1.a"
  ln -sf libluajit-5.1.a "${pkgdir}${PORTLIBS_PREFIX}/lib/libluajit.a"

  sed \
    -e "s|^relver=.*|relver=${relver}|" \
    -e "s|^prefix=.*|prefix=${PORTLIBS_PREFIX}|" \
    -e "s|^Libs\.private:.*|Libs.private: -lm -lnx|" \
    etc/luajit.pc > "${pkgdir}${PORTLIBS_PREFIX}/lib/pkgconfig/luajit.pc"

  install -dm 755 "${pkgdir}${PORTLIBS_PREFIX}/licenses/${pkgname}"
  install -m 644 COPYRIGHT "${pkgdir}${PORTLIBS_PREFIX}/licenses/${pkgname}/COPYRIGHT"
}
