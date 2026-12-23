## Gate A, Windows: run one tinytest file of the installed openfhe.R in this
## R process, with the at-home tests on. A RESULT line is printed only when
## the file runs to its end, so a log without one is a process that ended
## abnormally.
##   Rscript run-one.R <test file>
args <- commandArgs(trailingOnly = TRUE)
f <- args[1L]
library(openfhe.R)
cat(sprintf("THREADS %d (OMP_NUM_THREADS=%s, _R_CHECK_LIMIT_CORES_=%s)\n",
            get_num_threads(), Sys.getenv("OMP_NUM_THREADS", "unset"),
            Sys.getenv("_R_CHECK_LIMIT_CORES_", "unset")))
r <- tinytest::run_test_file(f, at_home = TRUE, verbose = 0)
ok <- as.logical(r)
cat(sprintf("RESULT %s: %d results, %d fails\n",
            sub("[.]R$", "", basename(f)), length(r), sum(!ok)))
if (any(!ok)) print(r[!ok])
quit(save = "no", status = if (any(!ok)) 1L else 0L)
