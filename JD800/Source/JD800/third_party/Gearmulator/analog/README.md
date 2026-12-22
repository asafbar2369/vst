# Gearmulator analog output stage

Files copied unchanged from Gearmulator (GPLv3, see ../LICENSE.md):

- `analog_path.h` from `source/ronaldo/jade/jadeLib/analog_path.h`
- `firMagnitudeFit.h` from `source/ronaldo/jade/jadeLib/firMagnitudeFit.h`

Upstream revision: https://github.com/dsp56300/gearmulator/tree/ad02e303ac2a390243de8136ef15ba2b14eba2b9

Upstream models the JD-990 board: PCM61P output, demultiplexer sample-and-hold, the
IC406B multiple-feedback reconstruction filter and the R408 / C407+C408 low shelf. A
published JD-800 specification lists the same PCM61P converter, but the JD-800 output
component values have not been checked against its service notes. The instrument uses
this stage only when the "Analog output" host parameter is on. It is off by default.
