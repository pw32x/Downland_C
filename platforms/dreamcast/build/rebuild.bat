@echo off
title Build
pushd "%~dp0"
dreamsdk-runner "make clean"
dreamsdk-runner "make"
popd