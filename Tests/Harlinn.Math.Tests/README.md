# Harlinn.Math.Tests

The default run samples 100,000 evenly spaced inputs for 
each floating-point range comparison. In Release builds, 
set `HARLINN_MATH_TESTS_EXHAUSTIVE` to restore exhaustive 
adjacent-representable-value scans. Debug vector tests 
retain their existing 20,000 random-input checks.

```powershell
$env:HARLINN_MATH_TESTS_EXHAUSTIVE = "1"
.\Harlinn.Math.Tests.exe --run_test=MathTests/OpenLibMSinFloatTest2
Remove-Item Env:HARLINN_MATH_TESTS_EXHAUSTIVE
```

Exhaustive range tests can take substantially longer than 
the default sampled tests.
