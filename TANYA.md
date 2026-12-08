# Tanya's Notes

## First-Time Setup
```
git clone https://github.com/GobySoft/lamss3
cd lamss3
./init.sh
lamss toolbox activate icex
lamss dependencies install
lamss build -D LAMSS_HYDROMAN_REPOSITORY=https://github.com/HydroMAN-MIT/HydroMAN.git
lamss mission sim icex20
```
Test if it worked:
```
lamss b --test
```
Note: Make sure you're only using Goby 3.9

## Start and Stop a Mission

Start a mission:
```
lamss mission sim <mission name>
```

Stop a mission:
```
lamss mission stop <mission name>
```

## Use the GUI

```
lamss toolbox activate gui
```

If it's the first time, install the dependencies:
```
lamss dep install
```

