#!/bin/bash

hexdump $1 -v -e '43/2 "%04X" "\n"' 
