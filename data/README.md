## Data READNE
There are 2 datasets that can be used for training a classification model

### [`compared_averaged_runs.parquet`](processed/compared_averaged_runs.parquet)

Averages the `cpu_time`, `wall_time`, and `blocked_time` across the 5 runs for HashJoin, MergeJoin.

Then merges the HashJoin and MergeJoin query of the same UID and saves which algorithm was faster for the 3 separate times in `faster_wall`, `faster_block`, `faster_cpu`.

Contains 24,320 elements.

### [`compared_unavergaed_runs.parquet](processed/compared_unaveraged_runs.parquet)

Same as `compared_averaged_runs.parquet` but does not average the runs beforehand. This means that the data can be slightly more random, but there are x5 more elements.

Couples a HashJoin query with a random MergeJoin query of the same UID and saves which algorithm was faster for the 3 separate times in `faster_wall`, `faster_block`, `faster_cpu`.

## Other datasets
If you wish to use the raw processed dataset with no averaging or aggregating of the join algorithms, use [`4-separate_ops_dataset.parquet`](/data/interim/4-separate_ops_dataset.parquet).

Contains 121,600 rows.