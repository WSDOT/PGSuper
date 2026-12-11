echo off

REM PGSuper (with TOGA) and PGSplice at the same time; pass /M to run several models at once
cscript.exe \ARP\PGSuper\RegressionTest\runregression.js /AAll /VRELEASE /Px64 %*
