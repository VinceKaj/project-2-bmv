from pathlib import Path

from loguru import logger
from tqdm import tqdm
import typer
import pandas as pd
import numpy as np
import re

from project_two_bmv.config import PROCESSED_DATA_DIR, RAW_DATA_DIR, INTERIM_DATA_DIR, TPCH_JOINS, TPCH_JOIN_COUNTS, TPCH_QUERY_REP_N, TPCH_QUERY_SET_N, IMDB_JOINS, IMDB_JOIN_COUNTS, IMDB_QUERY_REP_N, IMDB_QUERY_SET_N

app = typer.Typer()

@app.command()
def convert_raw_to_parquet(
    raw_dir: Path = RAW_DATA_DIR,
    interim_dir: Path = INTERIM_DATA_DIR,
    output_filename: str = "1-full_raw_dataset.parquet"
):
    """
    Convert all raw TSV files in raw_dir to a single dataframe parquet file in interim_dir.

    Parameters:
    - raw_dir: Path to the directory containing raw TSV files.
    - interim_dir: Path to the directory where the combined parquet file will be saved.
    - output_filename: Name of the output parquet file.
    """
    # Find all filenames in raw_dir ending in .tsv (excluding subdirectories)
    raw_files = list(raw_dir.glob("*.tsv"))

    all_dfs = []
    
    for tsv_file in tqdm(raw_files, desc="Reading TSV files"):
        df = pd.read_csv(tsv_file, delimiter="\t")
            
        all_dfs.append(df)
    
    combined_df = pd.concat(all_dfs, ignore_index=True)
    
    interim_dir.mkdir(parents=True, exist_ok=True)
    output_file = interim_dir / output_filename.replace('.csv', '.parquet')
    combined_df.to_parquet(output_file, index=False)
    
    logger.info(f"Combined dataset saved to {output_file}")

@app.command()
def add_uid(
    input_path: Path = INTERIM_DATA_DIR,
    output_path: Path = INTERIM_DATA_DIR,
    in_file: str = "1-full_raw_dataset.parquet",
    out_file: str = "x-queryid.parquet",
    join_counts = TPCH_JOIN_COUNTS,
    query_rep_n = TPCH_QUERY_REP_N,
    query_set_n = TPCH_QUERY_SET_N,
    joins = TPCH_JOINS,
):
    """
    Add unique identifiers to the dataset:
    - uid: Unique per compute configuration (cpu_n, total_ram, scale_factor) and join instance
    - query_id: Identifies the query (same across all compute configurations)
    - join_id: Identifies specific join within a query (same across all compute configurations)
    
    Each UID has 10 rows: 5 hash joins and 5 merge joins.

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    """
    logger.info("Adding uid, query_id, and join_id")
    df = pd.read_parquet(input_path/in_file)

    uid = 0
    uids = []
    for ct in join_counts:
        arr = np.tile(np.arange(uid, uid + ct), query_rep_n)
        uids.append(arr)
        uid += ct

    uids = np.concatenate(uids, dtype=np.int64)
    uids = np.tile(uids, joins) 
    
    final_uids = []
    for i in range(len(df) // query_set_n):
        final_uids.append(uids + query_set_n * i)
    final_uids = np.concatenate(final_uids, dtype=np.int64)

    df["uid"] = final_uids[: len(df)]
    
    query_ids = []
    for query_idx, ct in enumerate(join_counts):
        arr = np.full(ct * query_rep_n, query_idx, dtype=np.int64)
        query_ids.append(arr)
    
    query_ids = np.concatenate(query_ids, dtype=np.int64)
    query_ids = np.tile(query_ids, joins)  # Repeat for both join algorithms
    
    final_query_ids = []
    for i in range(len(df) // query_set_n):
        final_query_ids.append(query_ids)
    final_query_ids = np.concatenate(final_query_ids, dtype=np.int64)
    
    df["query_id"] = final_query_ids[: len(df)]
    
    # Build join_id
    join_ids = []
    for ct in join_counts:
        # For each query with ct joins, create IDs 0 to ct-1, repeated for each run
        for join_idx in range(ct):
            arr = np.full(query_rep_n, join_idx, dtype=np.int64)
            join_ids.append(arr)
    
    join_ids = np.concatenate(join_ids, dtype=np.int64)
    join_ids = np.tile(join_ids, joins)  # Repeat for both join algorithms
    
    # Repeat for all compute configurations
    final_join_ids = []
    for i in range(len(df) // query_set_n):
        final_join_ids.append(join_ids)
    final_join_ids = np.concatenate(final_join_ids, dtype=np.int64)
    
    df["join_id"] = final_join_ids[: len(df)]
    
    logger.info(f"Total rows: {len(df):,}")
    logger.info(f"Unique UIDs: {df['uid'].nunique():,}")
    logger.info(f"Unique query_ids: {df['query_id'].nunique():,}")
    logger.info(f"Unique join_ids (global): {df['join_id'].nunique():,}")
    logger.info(f"Total unique (query_id, join_id) pairs: {df[['query_id', 'join_id']].drop_duplicates().shape[0]:,}")

    df.to_parquet(output_path/out_file, index=False)
    logger.info(f"Dataset with uid, query_id, join_id saved to {output_path/out_file}")

@app.command()
def change_join_op_encodings(
    input_path: Path = INTERIM_DATA_DIR,
    output_path: Path = INTERIM_DATA_DIR,
    in_file: str = "2-filtered_runs_raw_dataset.parquet",
    out_file: str = "3-converted_joins_dataset.parquet",
    join_types = ["MergeJoin", "HashJoin"],
    replace_value = "_Join" # The _ signifies a synthetic value
):
    """
    Replace all HashJoin and MergeJoin operations in the dataset with a synthetic value.
    In this case, we replace them with '_Join', so the model cannot distinguish between them.

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    - join_types: List of join operation strings to be replaced.
    - replace_value: The synthetic value to replace the join operations with.
    """
    logger.info(f"Replacing {join_types} with '{replace_value}' in the dataset...")
    df = pd.read_parquet(input_path/in_file)

    # Replace each join type in the string columns
    for join_type in join_types:
        df['left_ops'] = df['left_ops'].str.replace(join_type, replace_value, regex=False)
        df['right_ops'] = df['right_ops'].str.replace(join_type, replace_value, regex=False)
        df['parent_ops'] = df['parent_ops'].str.replace(join_type, replace_value, regex=False)

    logger.info("Successfully replaced for left_ops, right_ops")

    df.to_parquet(output_path/out_file, index=False)
    logger.info(f"Replaced dataset saved to {output_path/out_file}")

@app.command()
def split_ops_columns(
    input_path: Path = INTERIM_DATA_DIR,
    output_path: Path = INTERIM_DATA_DIR,
    in_file: str = "3-converted_joins_dataset.parquet",
    out_file: str = "4-separate_ops_dataset.parquet",
):
    """
    Split the 'left_ops' and 'right_ops' columns into multiple separate columns based on comma separation.
    Additionally, create 'left_ops_last' and 'right_ops_last' columns that contain the first value
    from the respective split columns (since ops are in reverse chronological order).

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    """
    logger.info("Splitting 'ops' column into multiple columns...")

    df = pd.read_parquet(input_path/in_file)

    # Split both left_ops and right_ops columns
    for ops_col in ['left_ops', 'right_ops']:
        
        # Split the ops column into multiple columns
        ops_expanded = df[ops_col].str.split(', ', expand=True)
        ops_expanded.columns = [f'{ops_col}_{i+1}' for i in range(ops_expanded.shape[1])]
        
        df = pd.concat([df.drop(columns=[ops_col]), ops_expanded], axis=1)

    df['left_ops_last'] = df['left_ops_1']
    df['right_ops_last'] = df['right_ops_1']

    df.to_parquet(output_path/out_file)
    logger.info(f"Dataset with split 'left_ops' and 'right_ops' columns saved to {output_path}")


@app.command()
def enrich_schema_features(
    raw_dir: Path = INTERIM_DATA_DIR,
    output_dir: Path = INTERIM_DATA_DIR,
    in_file: str = "4-separate_ops_dataset.parquet",
    out_file: str = "5-schema_enriched_dataset.parquet",
    schema_col: str = "output_schema",
):
    """
    Parses a SQL schema string column and appends feature columns:
    - Count of each data type (count_bigint, count_varchar, etc.)
    - Total number of columns (total_cols)
    - Estimated row width in bytes (est_row_width)
    """

    TYPE_SPECS = {
        'BOOLEAN': 1, 'TINYINT': 1, 'SMALLINT': 2, 'INTEGER': 4, 'INT': 4,
        'BIGINT': 8, 'FLOAT': 4, 'DOUBLE': 8, 'DATE': 4, 'TIMESTAMP': 8,
        'VARCHAR': 16, 'CHAR': 8, 'TEXT': 32
    }

    # Helper: calculate decimal size based on precision
    def get_decimal_size(param_str):
        if not param_str:
            return 8 # default, not specified
        try:
            # Extract the first number (precision) from "15, 2"
            precision = int(param_str.split(',')[0].strip())
            
            # Common SQL storage heuristic:
            if precision <= 9: return 5
            elif precision <= 19: return 9
            elif precision <= 28: return 13
            else: return 17
        except:
            return 8 # Fallback; default

    def _parse_row(schema_str):
        features = {f'count_{k.lower()}': 0 for k in TYPE_SPECS.keys()}

        # Add decimal explicitly since we handle it dynamically
        features['count_decimal'] = 0
        features['total_schema_cols'] = 0
        
        if pd.isna(schema_str) or schema_str == "":
            return pd.Series(features)

        # Matches "TYPE" or "TYPE(ARGS)". 
        # Group 1 = Type Name, Group 2 = Arguments (inside parens)
        # This ignores commas inside the parentheses
        matches = re.finditer(r'([A-Za-z]+)(?:\(([^)]+)\))?', str(schema_str))
        
        width_accum = 0
        col_count = 0
        
        for match in matches:
            t_name = match.group(1).upper()
            t_params = match.group(2) # e.g. "15, 2" or None
            col_count += 1
            
            # Case 1: Handle DECIMAL dynamically
            if 'DECIMAL' in t_name or 'NUMERIC' in t_name:
                features['count_decimal'] += 1
                width_accum += get_decimal_size(t_params)
                continue

            # Case 2: handle standard types
            matched = False
            for known_type, size in TYPE_SPECS.items():
                if known_type in t_name:
                    features[f'count_{known_type.lower()}'] += 1
                    width_accum += size
                    matched = True
                    break
            
            # Fallback
            if not matched:
                width_accum += 4

        features['total_cols'] = col_count
        features['est_row_width'] = width_accum
        return pd.Series(features)

    logger.info("Processing schema features with dynamic sizing...")

    df = pd.read_parquet(raw_dir / in_file)
    new_features = df[schema_col].apply(_parse_row)
    new_df = pd.concat([df, new_features], axis=1)
    new_df.to_parquet(output_dir / out_file, index=False)

    logger.info("Schema features processed.")
    

@app.command()
def average_five_runs(
    input_path: Path = INTERIM_DATA_DIR,
    output_path: Path = INTERIM_DATA_DIR,
    in_file: str = "5-schema_enriched_dataset.parquet",
    out_file: str = "6-averaged_dataset.parquet",
    number_of_runs: int = 5,
):
    """
    Average the time of five runs for each uid and join_algorithm combination.
    Takes the mean of cpu_time, wall_time, and blocked_time, and takes the first value
    for all other columns (since they should be identical across runs).

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    """
    logger.info(f"Averaging {number_of_runs} runs per uid and join_algorithm...")
    
    df = pd.read_parquet(input_path / in_file)
    
    time_cols = ['cpu_time', 'wall_time', 'blocked_time']    
    agg_dict = {}
    
    for col in time_cols:
        if col in df.columns:
            agg_dict[col] = 'mean'
    
    # Take first value for all other columns (excluding grouping columns and time columns)
    # this avoids having duplicate columns because hash and merge values are the same
    grouping_cols = ['uid', 'join_algorithm']
    for col in df.columns:
        if col not in grouping_cols and col not in time_cols:
            agg_dict[col] = 'first'
    
    df_average = df.groupby(grouping_cols).agg(agg_dict).reset_index()
    
    logger.info(f"Original rows: {len(df):,}")
    logger.info(f"Averaged rows: {len(df_average):,} (expected: {(len(df) / number_of_runs):,.0f})")
    
    df_average.to_parquet(output_path / out_file, index=False)
    logger.info(f"Averaged dataset saved to {output_path / out_file}")

@app.command()
def match_averaged_runs(
    input_path: Path = PROCESSED_DATA_DIR,
    output_path: Path = PROCESSED_DATA_DIR,
    in_file: str = "5-schema_enriched_dataset.parquet",
    out_file: str = "compared_runs_dataset.parquet",
):
    """
    Match HashJoin and MergeJoin averaged runs by uid and determine which algorithm is faster.
    Creates columns indicating which algorithm is faster for wall_time, cpu_time, and blocked_time.
    Also calculates adjusted times by adding ordering times to MergeJoin.
    If the input file doesn't exist, runs average_five_runs first.

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    """
    
    logger.info("Matching HashJoin and MergeJoin averaged runs...")
    
    input_file = input_path / in_file
    df_average = pd.read_parquet(input_file)
    
    df_hash = df_average[df_average['join_algorithm'] == 'HashJoin'].copy()
    df_merge = df_average[df_average['join_algorithm'] == 'MergeJoin'].copy()
    
    logger.info(f"HashJoin entries: {len(df_hash)}")
    logger.info(f"MergeJoin entries: {len(df_merge)}")
    
    df_compared = df_hash.merge(df_merge, on='uid', suffixes=('_hash', '_merge'))
    
    logger.info(f"Matched {len(df_compared)} uid pairs")
    
    df_compared['cpu_time_merge_adjusted'] = (
        df_compared['cpu_time_merge'] + 
        df_compared['left_order_cpu_time_merge'] + 
        df_compared['right_order_cpu_time_merge']
    )
    df_compared['wall_time_merge_adjusted'] = (
        df_compared['wall_time_merge'] + 
        df_compared['left_order_wall_time_merge'] + 
        df_compared['right_order_wall_time_merge']
    )
    df_compared['blocked_time_merge_adjusted'] = (
        df_compared['blocked_time_merge'] + 
        df_compared['left_order_blocked_time_merge'] + 
        df_compared['right_order_blocked_time_merge']
    )
    
    # Determine which algorithm is faster for each metric (unadjusted)
    df_compared['faster_wall'] = df_compared.apply(
        lambda row: 'HashJoin' if row['wall_time_hash'] < row['wall_time_merge'] else 'MergeJoin', axis=1
    )
    df_compared['faster_cpu'] = df_compared.apply(
        lambda row: 'HashJoin' if row['cpu_time_hash'] < row['cpu_time_merge'] else 'MergeJoin', axis=1
    )
    df_compared['faster_blocked'] = df_compared.apply(
        lambda row: 'HashJoin' if row['blocked_time_hash'] < row['blocked_time_merge'] else 'MergeJoin', axis=1
    )
    
    # Determine which algorithm is faster for each metric (adjusted with ordering time)
    df_compared['faster_wall_adjusted'] = df_compared.apply(
        lambda row: 'HashJoin' if row['wall_time_hash'] < row['wall_time_merge_adjusted'] else 'MergeJoin', axis=1
    )
    df_compared['faster_cpu_adjusted'] = df_compared.apply(
        lambda row: 'HashJoin' if row['cpu_time_hash'] < row['cpu_time_merge_adjusted'] else 'MergeJoin', axis=1
    )
    df_compared['faster_blocked_adjusted'] = df_compared.apply(
        lambda row: 'HashJoin' if row['blocked_time_hash'] < row['blocked_time_merge_adjusted'] else 'MergeJoin', axis=1
    )
    
    # Remove ALL _merge suffix columns except timing columns, keeping only _hash versions without suffix
    # This includes ops columns, count columns, and all other metadata
    columns_to_drop = []
    columns_to_rename = {}
    
    # List of timing columns to keep with _merge suffix
    timing_cols_to_keep = [
        'cpu_time_merge', 'wall_time_merge', 'blocked_time_merge',
        'cpu_time_merge_adjusted', 'wall_time_merge_adjusted', 'blocked_time_merge_adjusted',
        'left_order_cpu_time_merge', 'left_order_wall_time_merge', 'left_order_blocked_time_merge',
        'right_order_cpu_time_merge', 'right_order_wall_time_merge', 'right_order_blocked_time_merge'
    ]
    
    timing_cols_hash = ['cpu_time_hash', 'wall_time_hash', 'blocked_time_hash']
    
    for col in df_compared.columns:
        # Drop ALL _merge suffixed columns except timing
        if col.endswith('_merge') and col not in timing_cols_to_keep:
            columns_to_drop.append(col)
        # Rename ALL _hash suffixed columns to remove suffix except timing
        elif col.endswith('_hash') and col not in timing_cols_hash:
            columns_to_rename[col] = col[:-5]  # Remove '_hash' suffix
    
    df_compared = df_compared.drop(columns=columns_to_drop)
    df_compared = df_compared.rename(columns=columns_to_rename)
    
    # Save compared dataset
    output_path.mkdir(parents=True, exist_ok=True)
    df_compared.to_parquet(output_path / out_file, index=False)
    logger.info(f"Compared dataset saved to {output_path / out_file}")

@app.command()
def match_unaveraged_runs(
    input_path: Path = INTERIM_DATA_DIR,
    output_path: Path = PROCESSED_DATA_DIR,
    in_file: str = "5-schema_enriched_dataset.parquet",
    out_file: str = "compared_unaveraged_runs.parquet",
    random_seed: int = 42,
):
    """
    Match random HashJoin runs to random MergeJoin runs for the same uid.
    Each uid will have 5 comparison entries (one per run pairing).
    Creates columns indicating which algorithm is faster for wall_time, cpu_time, and blocked_time.

    Parameters:
    - input_path: Path to the directory containing the input parquet file.
    - output_path: Path to the directory where the output parquet file will be saved.
    - in_file: Name of the input parquet file.
    - out_file: Name of the output parquet file.
    - random_seed: Random seed for reproducible pairing.
    """
    logger.info("Matching random HashJoin and MergeJoin runs...")
    
    df = pd.read_parquet(input_path / in_file)
    
    df_hash = df[df['join_algorithm'] == 'HashJoin'].copy()
    df_merge = df[df['join_algorithm'] == 'MergeJoin'].copy()
    
    logger.info(f"HashJoin entries: {len(df_hash)}")
    logger.info(f"MergeJoin entries: {len(df_merge)}")
    
    # Metadata columns to preserve (everything except timing and join_algorithm)
    time_cols = ['cpu_time', 'wall_time', 'blocked_time']
    exclude_cols = time_cols + ['join_algorithm', 'uid']
    metadata_cols = [col for col in df.columns if col not in exclude_cols]
    
    results = []
    
    for uid in tqdm(df['uid'].unique(), desc="Pairing runs"):
        hash_runs = df_hash[df_hash['uid'] == uid]
        merge_runs = df_merge[df_merge['uid'] == uid]
        
        # If both algorithms have runs for this uid
        if len(hash_runs) > 0 and len(merge_runs) > 0:
            # Randomly pair 5 runs from each algorithm
            n_pairs = min(5, len(hash_runs), len(merge_runs))
            
            hash_sample = hash_runs.sample(n=n_pairs, random_state=random_seed)
            merge_sample = merge_runs.sample(n=n_pairs, random_state=random_seed)
            
            for (_, hash_row), (_, merge_row) in zip(hash_sample.iterrows(), merge_sample.iterrows()):
                # Calculate adjusted times for merge
                merge_cpu_adjusted = merge_row['cpu_time'] + merge_row['left_order_cpu_time'] + merge_row['right_order_cpu_time']
                merge_wall_adjusted = merge_row['wall_time'] + merge_row['left_order_wall_time'] + merge_row['right_order_wall_time']
                merge_blocked_adjusted = merge_row['blocked_time'] + merge_row['left_order_blocked_time'] + merge_row['right_order_blocked_time']
                
                comparison = {
                    'uid': uid,
                    'cpu_time_hash': hash_row['cpu_time'],
                    'cpu_time_merge': merge_row['cpu_time'],
                    'cpu_time_merge_adjusted': merge_cpu_adjusted,
                    'wall_time_hash': hash_row['wall_time'],
                    'wall_time_merge': merge_row['wall_time'],
                    'wall_time_merge_adjusted': merge_wall_adjusted,
                    'blocked_time_hash': hash_row['blocked_time'],
                    'blocked_time_merge': merge_row['blocked_time'],
                    'blocked_time_merge_adjusted': merge_blocked_adjusted,
                    'faster_wall': 'HashJoin' if hash_row['wall_time'] < merge_row['wall_time'] else 'MergeJoin',
                    'faster_cpu': 'HashJoin' if hash_row['cpu_time'] < merge_row['cpu_time'] else 'MergeJoin',
                    'faster_blocked': 'HashJoin' if hash_row['blocked_time'] < merge_row['blocked_time'] else 'MergeJoin',
                    'faster_wall_adjusted': 'HashJoin' if hash_row['wall_time'] < merge_wall_adjusted else 'MergeJoin',
                    'faster_cpu_adjusted': 'HashJoin' if hash_row['cpu_time'] < merge_cpu_adjusted else 'MergeJoin',
                    'faster_blocked_adjusted': 'HashJoin' if hash_row['blocked_time'] < merge_blocked_adjusted else 'MergeJoin',
                }
                
                # Add metadata columns
                for col in metadata_cols:
                    # Use merge_row for left/right_order timing columns
                    if col in ['left_order_cpu_time', 'left_order_blocked_time', 'left_order_wall_time',
                               'right_order_cpu_time', 'right_order_blocked_time', 'right_order_wall_time']:
                        comparison[col] = merge_row[col]
                    else:
                        # Use hash_row for other metadata (should be identical across both)
                        comparison[col] = hash_row[col]
                
                results.append(comparison)
    
    df_compared = pd.DataFrame(results)
    
    logger.info(f"Created {len(df_compared)} comparison entries (expected: {df['uid'].nunique() * 5})")
    
    output_path.mkdir(parents=True, exist_ok=True)
    df_compared.to_parquet(output_path / out_file, index=False)
    logger.info(f"Compared unaveraged dataset saved to {output_path / out_file}")

@app.command()
def main(
    input_path: Path = RAW_DATA_DIR,
):
    convert_raw_to_parquet(
        raw_dir=input_path,
        output_filename="1-full_raw_dataset.parquet"
    )

    add_uid(
        in_file="1-full_raw_dataset.parquet",
        out_file="2-query_id_dataset.parquet",
    )

    change_join_op_encodings(
        in_file = "2-query_id_dataset.parquet",
        out_file = "3-converted_joins_dataset.parquet",
        join_types = ["MergeJoin", "HashJoin"],
    )
        
    split_ops_columns(
        in_file="3-converted_joins_dataset.parquet",
        out_file="4-separate_ops_dataset.parquet"
    )

    enrich_schema_features(
        in_file="4-separate_ops_dataset.parquet",
        out_file="5-schema_enriched_dataset.parquet"
    )

    average_five_runs(
        in_file="5-schema_enriched_dataset.parquet",
        out_file="6-averaged_runs_dataset.parquet"
    )

    match_averaged_runs(
        in_file="6-averaged_runs_dataset.parquet",
        input_path=INTERIM_DATA_DIR,
        out_file="compared_averaged_runs.parquet",
    )

    match_unaveraged_runs(
        in_file="5-schema_enriched_dataset.parquet",
        input_path=INTERIM_DATA_DIR,
        out_file="compared_unaveraged_runs.parquet",
    )

    logger.info("Processing IMDB dataset...")
        
    convert_raw_to_parquet(
        raw_dir=RAW_DATA_DIR / "imdb",
        interim_dir=INTERIM_DATA_DIR / "imdb",
        output_filename="1-full_raw_dataset.parquet"
    )

    add_uid(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=INTERIM_DATA_DIR / "imdb",
        in_file="1-full_raw_dataset.parquet",
        out_file="2-query_id_dataset.parquet",
        join_counts = IMDB_JOIN_COUNTS,
        query_rep_n = IMDB_QUERY_REP_N,
        query_set_n = IMDB_QUERY_SET_N,
        joins = IMDB_JOINS,
    )

    change_join_op_encodings(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=INTERIM_DATA_DIR / "imdb",
        in_file="2-query_id_dataset.parquet",
        out_file="3-converted_joins_dataset.parquet",
        join_types=["MergeJoin", "HashJoin"],
    )
        
    split_ops_columns(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=INTERIM_DATA_DIR / "imdb",
        in_file="3-converted_joins_dataset.parquet",
        out_file="4-separate_ops_dataset.parquet"
    )

    enrich_schema_features(
        raw_dir=INTERIM_DATA_DIR / "imdb",
        output_dir=INTERIM_DATA_DIR / "imdb",
        in_file="4-separate_ops_dataset.parquet",
        out_file="5-schema_enriched_dataset.parquet"
    )

    average_five_runs(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=INTERIM_DATA_DIR / "imdb",
        in_file="5-schema_enriched_dataset.parquet",
        out_file="6-averaged_runs_dataset.parquet",
        number_of_runs=IMDB_QUERY_REP_N
    )

    match_averaged_runs(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=PROCESSED_DATA_DIR / "imdb",
        in_file="6-averaged_runs_dataset.parquet",
        out_file="compared_averaged_runs.parquet",
    )

    match_unaveraged_runs(
        input_path=INTERIM_DATA_DIR / "imdb",
        output_path=PROCESSED_DATA_DIR / "imdb",
        in_file="5-schema_enriched_dataset.parquet",
        out_file="compared_unaveraged_runs.parquet",
    )
    
    logger.info("IMDB dataset processing complete!")


if __name__ == "__main__":
    app()
