# Source after setting root. The C build keeps its original paths.
export PHONEME_VM="${PHONEME_VM:-c}"
case "$PHONEME_VM" in
 c)
  cldc_target=linux_trimui
  cldc_build="$root/build/cldc"
  midp_build="$root/build/midp"
  test_build="$root/build"
  vm_suffix=
  ;;
 asm|jit)
  cldc_target=linux_arm
  vm_build="$root/build/vm/$PHONEME_VM"
  cldc_build="$vm_build/cldc"
  midp_build="$vm_build/midp"
  test_build="$vm_build/tests"
  vm_suffix="-$PHONEME_VM"
  ;;
 *) echo "Unknown VM mode: $PHONEME_VM. Choose c, asm, or jit." >&2; exit 1 ;;
esac
cldc_build="${PHONEME_CLDC_BUILD_DIR:-$cldc_build}"
cldc_dist="${PHONEME_CLDC_DIST_DIR:-$cldc_build/$cldc_target/dist}"
midp_build="${PHONEME_MIDP_BUILD_DIR:-$midp_build}"
