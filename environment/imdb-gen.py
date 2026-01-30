import duckdb as ddb
import os
import tarfile
import urllib.request
import subprocess
from glob import glob

IMDB_URL = "http://event.cwi.nl/da/job/imdb.tgz"

BASE_DIR = "/data/imdb"
RAW_DIR = os.path.join(BASE_DIR, "raw")
UTF8_DIR = os.path.join(BASE_DIR, "utf8")
OUT_DIR = os.path.join(BASE_DIR, "parquet")

ARCHIVE_PATH = os.path.join(RAW_DIR, "imdb.tgz")

os.makedirs(RAW_DIR, exist_ok=True)
os.makedirs(UTF8_DIR, exist_ok=True)
os.makedirs(OUT_DIR, exist_ok=True)

if not os.path.exists(ARCHIVE_PATH):
    print("IMDB archive not found. Downloading...")
    urllib.request.urlretrieve(IMDB_URL, ARCHIVE_PATH)
else:
    print("IMDB archive already exists. Skipping download.")

raw_csvs = glob(os.path.join(RAW_DIR, "*.csv"))
if not raw_csvs:
    print("Extracting IMDB dataset...")
    with tarfile.open(ARCHIVE_PATH, "r:gz") as tar:
        tar.extractall(RAW_DIR)
else:
    print("CSV files already extracted. Skipping extraction.")

raw_csvs = glob(os.path.join(RAW_DIR, "*.csv"))

for csv in raw_csvs:
    out_csv = os.path.join(UTF8_DIR, os.path.basename(csv))

    print(f"Normalizing CSV: {os.path.basename(csv)}")


    proc = subprocess.run(
        ["iconv", "-f", "UTF-8", "-t", "UTF-8", "-c", csv],
        capture_output=True,
        check=True
    )

    text = proc.stdout.decode("utf-8", errors="strict")


    text = text.replace('\\"', '""')

    with open(out_csv, "w", encoding="utf-8", newline="") as f:
        f.write(text)

print("Converting CSV files to Parquet...")

con = ddb.connect()

utf8_csvs = glob(os.path.join(UTF8_DIR, "*.csv"))
if not utf8_csvs:
    raise RuntimeError("No UTF-8 CSV files found!")

for csv_file in utf8_csvs:
    table = os.path.splitext(os.path.basename(csv_file))[0]
    print(f"Processing {table}...")

    con.execute(f"""
        CREATE TABLE {table} AS
        SELECT * FROM read_csv_auto(
            '{csv_file}',
            HEADER=false,
            strict_mode=false,
            all_varchar=true,
            quote='"',
            escape=''
        )
    """)

    con.execute(f"""
        COPY {table}
        TO '{OUT_DIR}/{table}.parquet'
        (FORMAT PARQUET)
    """)

    con.execute(f"DROP TABLE {table}")

con.close()

print("IMDB dataset ready at /data/imdb/parquet")