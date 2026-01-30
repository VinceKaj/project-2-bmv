RAM=4G

cmake .
make

echo Generating TPC-H dataset... it might take several minutes.
echo 0/4 TPCH SF 0.5 ...
./query 0 /data/tpch_0.5 ./tpch_0.5_$RAM.tsv
echo 1/4 TPCH SF 1 ...
./query 0 /data/tpch_1 ./tpch_1_$RAM.tsv
echo 2/4 TPCH SF 2 ...
./query 0 /data/tpch_2 ./tpch_2_$RAM.tsv
echo 3/4 TPCH SF 4 ...
./query 0 /data/tpch_2 ./tpch_4_$RAM.tsv
echo 4/4 Completed :--:

