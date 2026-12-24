## Gate A, Windows, fourth run: build with debug information and without
## stripping, so that gdb names every frame with its function and source
## line. Appends -g1 (function names and line tables, no local variables,
## which keeps the DLL of the whole OpenFHE library to a manageable size)
## to the compiler commands in R's Makeconf (CC, CXX,
## CXX11 ... CXX23), which reaches the R wrapper and the CMake build of the
## vendored OpenFHE (inst/build_openfhe.sh takes its CXX from
## `R CMD config CXX17`), and removes the -s (strip) option from the link
## flags. -g1 does not change the generated code.
makeconf <- file.path(R.home("etc"), .Platform$r_arch, "Makeconf")
if (!file.exists(makeconf)) makeconf <- file.path(R.home("etc"), "Makeconf")
lines <- readLines(makeconf)
cmd <- grepl("^(CC|CXX|CXX11|CXX14|CXX17|CXX20|CXX23)[ \t]*=[ \t]*\\S", lines)
lines[cmd] <- paste(lines[cmd], "-g1")
## R for Windows sets DLLFLAGS=-s in an indented line under "ifdef DEBUG
## ... else"; the fourth run missed it by matching only at column 0
lnk <- grepl("^[ \t]*(DLLFLAGS|LINKFLAGS|SHLIB_LDFLAGS|SHLIB_CXXLDFLAGS)[ \t]*[+]?=", lines)
lines[lnk] <- gsub("(^|[ \t=])-s([ \t]|$)", "\\1\\2", lines[lnk])
writeLines(lines, makeconf)
cat("Makeconf:", makeconf, "\n")
cat(paste0("  ", lines[cmd | lnk]), sep = "\n")
