# Sourced by tests/master_server/build.sh. NumCpp asks for C++17.
more="-std=gnu++17 -Wno-psabi -Dkiss_fft_scalar=double -isystem /headers/numcpp -isystem /headers/kissfft -isystem /headers/boost_1_75_0 \
  -fmacro-prefix-map=/headers/numcpp=$BUILT_IN"
