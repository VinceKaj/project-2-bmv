from pathlib import Path

from dotenv import load_dotenv
from loguru import logger

# Load enviuvronment variables from .env file if it exists
load_dotenv()

# Paths
PROJ_ROOT = Path(__file__).resolve().parents[1]
logger.info(f"PROJ_ROOT path is: {PROJ_ROOT}")

DATA_DIR = PROJ_ROOT / "data"
RAW_DATA_DIR = DATA_DIR / "raw"
INTERIM_DATA_DIR = DATA_DIR / "interim"
PROCESSED_DATA_DIR = DATA_DIR / "processed"
EXTERNAL_DATA_DIR = DATA_DIR / "external"

MODELS_DIR = PROJ_ROOT / "models"

REPORTS_DIR = PROJ_ROOT / "reports"
FIGURES_DIR = REPORTS_DIR / "figures"

TPCH_JOIN_COUNTS = [8, 2, 1, 5, 7, 5, 3, 4, 1, 1, 1, 2, 2, 3, 2, 1, 5, 5, 1]
TPCH_QUERY_REP_N = 5
TPCH_QUERY_SET_N = sum(TPCH_JOIN_COUNTS)
TPCH_JOINS = 2

IMDB_JOIN_COUNTS = [6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 7, 7, 7, 8, 8, 8]
IMDB_QUERY_REP_N = 5
IMDB_QUERY_SET_N = sum(IMDB_JOIN_COUNTS)
IMDB_JOINS = 2

try:
    from tqdm import tqdm

    logger.remove(0)
    logger.add(lambda msg: tqdm.write(msg, end=""), colorize=True)
except ModuleNotFoundError:
    pass
