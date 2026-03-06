#!/bin/bash

rm output/*
rm error-*.txt

for i in $(seq 1 5000); do
    echo "Simulazione $i/5000"

    make run >> /dev/null 2>> error-gen.txt
    make overload >> /dev/null 2>> error-ovr.txt
    make timeout >> /dev/null 2>> error-tim.txt
done
