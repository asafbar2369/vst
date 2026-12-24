# JD-800 spectral audit

The analysis target uses the bundled JUCE source. No reference audio is included. Use only authorized stereo MP3 inputs named 11.mp3 through 88.mp3 (bank and program digits 1 to 8).

```powershell
cmake -S compare -B analysis -A x64
cmake --build analysis --config Release --target measure -- /m:1 /p:CL_MPCount=3
$exe = './analysis/measure_artefacts/Release/measure.exe'
& $exe ref (Resolve-Path 'D:\private\reference').Path reference.csv
& $exe vst (Resolve-Path 'win64/plugin_jd800_artefacts/Release/VST3/Roland JD-800.vst3').Path plugin.csv
```

Compute a median per program separately for reference rows of kind win and nonsilent test rows. Compare the resulting 64 pairs per metric with median absolute difference. Parameters and limitations are explained in Comparison.html supplied with the private build. The key column for a reference window is its start frame in units of 4096 samples. The energy column contains FFT-domain sums and is only used for silent-trial rejection. The report uses three-decimal rounded per-patch values. Results cannot establish hardware identity.
