# GD Level Importer

An iOS-only Geode mod that adds one **IMPORT** button to Geometry Dash's **My Levels** page.

## Features

- Opens the iOS Files picker.
- Imports multiple local level files in one selection.
- Adds valid imported levels to the top of **My Levels**.
- Supports level files with the extensions `.gmd`, `.gmd2`, and `.lvl`.
- Shows a summary when files are imported or rejected.

This mod deliberately does not export levels or import level lists.

## Target

- Geometry Dash: **2.2091**
- Geode: **6.0.0 or newer**
- Platform: **iOS / ARM64**

## Build

The GitHub Actions workflow builds the iOS `.geode` package when this branch is pushed. Open the repository's **Actions** tab, open the latest **Build iOS Geode Mod** run, and download the `GD-Level-Importer-iOS` artifact.

## Install

On the iOS device, open the `.geode` file with Geode's mod installer / launcher. Open **My Levels** in Geometry Dash and tap **IMPORT**.

## Notes

- The importer handles level data; it does not import custom song audio from a `.gmd2` archive.
- Back up your Geometry Dash save before installing mods or importing unfamiliar level files.
