#!/bin/bash
# helper: kwpy.sh <script.py (forward-slash abs path)> [script args]  -> runs through kw_run.ps1 py
S="$1"; shift
if [ -n "$*" ]; then
powershell -NoProfile -Command "& 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1' py '$S' -ScriptArgs '$*'" 2>&1 | grep -v "Running start-up script\|registering <class\|Python enabled\|Using Python\|pip-enabled" 
else
powershell -NoProfile -Command "& 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1' py '$S'" 2>&1 | grep -v "Running start-up script\|registering <class\|Python enabled\|Using Python\|pip-enabled" 
fi
