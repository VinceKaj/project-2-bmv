RAM=4G

cmake .
make

echo Generating IMDB dataset... it might take several minutes.
echo 0/1 IMDB...
./query 1 /data/imdb/parquet/ ./imdb_$RAM.tsv
echo 1/1 Completed :--:
