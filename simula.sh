#!/bin/bash

rm output-*.txt
rm error-*.txt

for i in $(seq 1 5000); do
    echo "Simulazione $i/5000"

    make run >> output-gen.txt 2>> error-gen.txt
    make overload >> output-ovr.txt 2>> error-ovr.txt
    make timeout >> output-tim.txt 2>> error-tim.txt
done