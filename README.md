[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/jZYLDMog)


# CS-403 ML Project 2: Machine Learning Optimization for Database Joins

## Project Organization

```
├── README.md          <- The top-level README for developers using this project.
├── data
│   ├── interim        <- Intermediate data that has been transformed.
│   ├── processed      <- The final, canonical data sets for modeling.
│   └── raw            <- The original, immutable data dump.
│
├── environment        <- Velox environment used for generating the dataset
│
├── models             <- Trained and serialized models and model summaries
│
├── notebooks          <- Jupyter notebooks. Naming convention is a number (for ordering),
│                         the creator's initials, and a short `-` delimited description, e.g.
│                         `1.0-vad-data-exploration.ipynb`.
│
├── pyproject.toml     <- Project configuration file with package metadata for 
│                         project_2_bmv and configuration for tools like black
│
├── reports            <- Generated analysis as HTML, PDF, LaTeX, etc.
│   └── figures        <- Generated graphics and figures to be used in reporting
│
├── requirements.txt   <- The requirements file for reproducing the analysis environment, e.g.
│                         generated with `pip freeze > requirements.txt`
│
└── src                <- Source code for use in this project.
    │
    ├── __init__.py             <- Makes project_2_vbm a Python module
    │
    ├── config.py               <- Store useful variables and configuration
    │
    ├── dataset.py              <- Scripts to download or generate data
```

--------


## Requirements
### Generating the dataset
- The project is configured to work under AArch64 and was tested on Apple Silicon (ARM64).
- At least 16GB of memory is required.

> **Note:** If you are using a different architecture (e.g., x86_64), some scripts or Docker images may not work out of the box and could require additional configuration.


# Usage

A guide to reproduce our results from the report.

## 1. Configuration
### 1.1 Generating the dataset
We highly recommend using the already generated dataset available in the [./data](./data/) directory. Generating the entire dataset may take several hours and, depending on your system architecture, might be impossible without deeper configuration.

If you **DO NOT** want to generate dataset go to section TRAINING MODEL @Vincent

### 1.2.a Pulling the Docker image from Docker Hub (Preferred)
```bash
docker pull michauekg/velox-ml
```
**Remarks:**
- The image is configured for ARM64 (Apple Silicon, some ARM servers). See requirements above.
- If you are on x86_64, building the image yourself may be necessary (see below).



### 1.2.b **OR** Building the Docker image
If you cannot use the prebuilt image, build it manually in the `environment/` directory:
```bash
docker build -t velox-ubuntu .
```
**Remarks:**
- Building the image may take up to 2 hours and requires a stable internet connection.
- The image is configured for ARM64. For x86_64, you may need to adjust the Dockerfile or install additional dependencies.



### 1.3 Running the container
To run the container:
```bash
docker run --memory=<RAM> --memory-swap=64g --rm -d -v "/data:/data" -p 2222:22 --name velox-ubuntu-cont michauekg/velox-ml
```
**Remarks:**
- Replace `<RAM>` with the amount of physical RAM to allocate for the dataset generator (e.g., `16g`).

### 1.4 Opening a remote VS Code session
To connect via SSH in VS Code, create a new SSH connection:
```bash
ssh root@localhost -p 2222
```
**Password:** `root`

> **Tip:** You can use the Remote - SSH extension in VS Code for a seamless experience.


### 1.5 Cloning the repository inside the container
> **Warning**: This part of configuration should be run inside the docker container.

To clone the repository using SSH:

1. Generate a private-public key pair (press `Enter` multiple times, leave the passphrase empty):
    ```bash
    ssh-keygen
    ```
2. Copy the public key to your GitHub account (`Settings` → `SSH and GPG keys` → `New SSH key`):
    ```bash
    cat ~/.ssh/id_rsa.pub
    ```
3. After a minute, clone the repository via SSH (preferably inside the `/data` directory so it will persist after removing the container):
    ```bash
    git clone git@github.com:CS-433/project-2-vbm.git
    ```
4. It is strongly recommended to copy the `~/.ssh` directory to `/data/.ssh` so you won't have to repeat this process each time you run the container:
    ```bash
    cp -r ~/.ssh /data/.ssh
    ```
5. Next time, copy it back:
    ```bash
    cp -r /data/.ssh ~/ 
    ```

> **Warning:** Never share your private key (`id_rsa`) publicly. Only the public key (`id_rsa.pub`) should be uploaded to GitHub.


### 1.6 Generating the TPCH tables
> **Warning**: This part of configuration should be run inside the docker container.

To generate the TPC-H tables, run the following steps inside the container:

1. **Navigate to the repo**
   ```bash
   cd /data/project-2-vbm
   ```
2. **Install Python dependencies**
   ```bash
   pip install -e .
   ```
3. **Navigate to the environment directory**
   ```bash
   cd environment
   ```
4. **Run the TPC-H generator**
   ```bash
   python3 tpc-h-gen.py
   ```

This script will generate TPC-H workloads with different scale factors and store them under:
```
/data/tpch_
```

> **Note:** Generation may take several minutes and require significant RAM and disk space.



### 1.7 Generating the IMDB (JOB) tables
> **Warning**: This part of configuration should be run inside the docker container.

The IMDB dataset (used in the Join Order Benchmark) can be generated entirely inside the Docker container using the provided script. No manual data copying is required.

Run the following steps inside the container:

1. **Navigate to the repo**
    ```bash
    cd /data/project-2-vbm
    ```
2. **Install Python dependencies**
    ```bash
    pip install -e .
    ```
3. **Navigate to the environment directory**
    ```bash
    cd environment
    ```
4. **Run the IMDB generator**
    ```bash
    python3 imdb-gen.py
    ```
    This script will automatically:
    - Download the IMDB (JOB) dataset if not present
    - Normalize text encoding and CSV formatting
    - Convert all tables to Parquet
    - Store the final dataset under `/data/imdb/parquet/`

5. **Convert dataset column names**
    ```bash
    python3 fix_imdb_columns.py
    ```
    This script will:
    - Convert column names to the proper headers (e.g., "id", "name", etc.)
    - Convert the columns into the correct types (not just VARCHAR)
    - Store the final dataset under `/data/imdb/parquet/`

> **Warning:** Generation may take several minuts and requires stable internet connection.


#### 1.8 Output

After successful execution, the following directory will be available:
```
/data/imdb/parquet/
```


### 1.9 Running TPCH and IMDB generators (shortcut scripts)
> **Warning**: This part of configuration should be run inside the docker container.

To build and run the generation of the TPC-H dataset:
```bash
./generator_tpch.sh
```
To build and run the generation of the IMDB dataset:
```bash
./generator_imdb.sh
```

> **Note:** These scripts must be run from the `environment/velox_query_executor/` directory. Make sure you have execution permissions (`chmod +x scriptname.sh`).

## 2 Data & Model

### 2.1 Setup environment

Create a python virtual environment (venv) with python version=3.12

```
python -m venv .venv
source .venv/bin/activate
```

and install all required packages in [pyproject.toml](pyproject.toml)

```
pip install -e .
```

### 2.2 Process dataset

Place the data you generated in `1.9` into [/data/raw/](/data/raw/) and run the following command:

```python project_two_bmv/dataset.py main```

This will generate a few parquet files in the /data subdirectories.

### 2.3 Training and evaluating model

All the code for training and evaluating our final model can be found in the [run.ipynb](notebooks/run.ipynb) notebook. It assumes the final dataset is stored in [data/processed](/data/processed/).

### 2.4 Cross validation

If you want to recreate our steps of cross validation and hyper parameter tuning, see this notebook: [2.1-vad-engineered-tree-model.ipynb](/notebooks/2.1-vad-engineered-tree-model.ipynb).
