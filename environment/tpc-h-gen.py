import duckdb as ddb
import os

scales = [0.5, 1, 2, 4, 8]

# Create output directory if it doesn't exist
for scale in scales:
    os.makedirs(f"/data/tpch_{scale}", exist_ok=True)

# Connect to DuckDB (in-memory)
con = ddb.connect()

# Install and load the TPC-H extension
con.execute("INSTALL tpch;")
con.execute("LOAD tpch;")

tables = [
    "lineitem", "orders", "customer",
    "nation", "region", "part", "supplier", "partsupp"
]

for scale in scales:
    # Drop tables
    for table in tables:
        con.execute(f'DROP TABLE IF EXISTS {table}')

    # Generate data
    con.execute(f"CALL dbgen(sf={scale});")

    # Export all TPC-H tables to Parquet
    for t in tables:
        con.execute(f"COPY {t} TO '/data/tpch_{scale}/{t}.parquet' (FORMAT PARQUET);")

con.close()
