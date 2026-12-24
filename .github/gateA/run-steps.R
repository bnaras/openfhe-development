## Gate A, Windows, third run: run one tinytest file of the installed
## openfhe.R in this R process, one top-level expression at a time, and write
## a STEP line to stderr (unbuffered) before each, so a process that ends
## abnormally shows which expression was running. The expressions are the
## file's own, parsed from it, not a copy. A RESULT line goes to stdout only
## when the file runs to its end.
##   Rterm --file=run-steps.R --args <test file>
args <- commandArgs(trailingOnly = TRUE)
f <- args[1L]
library(openfhe.R)
library(tinytest)
say <- function(...) {
  cat(format(Sys.time(), "%H:%M:%OS3"), " ", ..., "\n", sep = "", file = stderr())
  flush(stderr())
}
say(sprintf("THREADS %d (OMP_NUM_THREADS=%s, _R_CHECK_LIMIT_CORES_=%s)",
            get_num_threads(), Sys.getenv("OMP_NUM_THREADS", "unset"),
            Sys.getenv("_R_CHECK_LIMIT_CORES_", "unset")))
exprs <- parse(f, keep.source = TRUE)
src <- attr(exprs, "srcref")
n <- 0L
fails <- 0L
for (i in seq_along(exprs)) {
  say(sprintf("STEP %d: %s", i, substr(as.character(src[[i]])[1L], 1L, 70L)))
  val <- eval(exprs[[i]], envir = globalenv())
  if (inherits(val, "tinytest")) {
    n <- n + 1L
    if (!isTRUE(as.logical(val))) fails <- fails + 1L
  }
}
say("END")
cat(sprintf("RESULT %s: %d results, %d fails\n",
            sub("[.]R$", "", basename(f)), n, fails))
quit(save = "no", status = if (fails > 0L) 1L else 0L)
