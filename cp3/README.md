# cp3/: Checkpoint 3 analysis (fixed point)

| Path | Content |
|---|---|
| `LIBRARIES.md` | the search for C/C++ fixed-point libraries (Part III, Section 3) |
| `scripts/data_ranges.py` → `results/data_ranges.md` | value ranges of the features and distances, used to pick the binary points |
| `scripts/fx_accuracy_sweep.py`, `scripts/plot_fx_accuracy.py` → `results/fx_accuracy*.{csv,md}` | accuracy for every format, binary point, data set and K (Part III, Section 6, Appendix A) |
| `scripts/analysis/s9_exact*.sh` → `results/s9_exact*_laptop.txt` | exactness sweeps: every new switch against the reference classes (618 builds) |
| `results/s9_reference.txt` | reference class checksums for every data set and K |
| `results/ea_*.txt` | early-abandoning exactness and interval tests (laptop, ratios only) |
| `scripts/analysis/goals_table.py`, `energy_estimate.py`, `arm_study_table.py` | the goals table, the ZedBoard energy estimate and the ARM study tables of the report |
| `scripts/analysis/pca_*.py`, `pivot_est.py` | estimates used to choose the PCA pruning parameters |
