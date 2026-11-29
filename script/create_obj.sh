#!/bin/bash

mkdir -p meshes

yes 'v 1.234567 -2.345678 3.456789' | head -n 33350 > meshes/small.obj
yes 'v 1.234567 -2.345678 3.456789' | head -n 80000 > meshes/medium.obj
yes 'v 1.234567 -2.345678 3.456789' | head -n 4000000 > meshes/large.obj
yes 'v 1.234567 -2.345678 3.456789' | head -n 8000000 > meshes/large.obj