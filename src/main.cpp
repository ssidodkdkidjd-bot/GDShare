#include <Geode/Loader.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LocalLevelManager.hpp>
#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/mapping/DS_Dictionary.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/cocos/support/zip_support/ZipUtils.h>

#include <asp/fs/Path.hpp>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

using namespace geode::prelude;

static const file::FilePickOptions IMPORT_OPTIONS {
    std::nullopt,
    {{
        "Geometry Dash level files",
        { "gmd", "gmd2", "lvl" }
    }}
};

// GMD files are plist data. Some older files omit the XML wrapper or gjver
// attribute, so normalize those forms before asking DS_Dictionary to parse.
static void normalizePlist(std::string& data) {
    for (char& ch : data) {
        if (ch == '\0') ch = ' ';
    }

    auto headerPos = data.substr(0, 100).find("<plist version=\"1.0\">");
    if (headerPos != std::string::npos) {
        data.replace(headerPos, 21, "<plist version=\"1.0\" gjver=\"2.0\">");
    }

    if (!data.starts_with("<?xml version")) {
        if (data.substr(0, 100).find("<plist version") == std::string::npos) {
            data = "<?xml version=\"1.0\"?><plist version=\"1.0\" gjver=\"2.0\"><dict><k>root</k>" +
                data + "</dict></plist>";
        }
        else {
            data = "<?xml version=\"1.0\"?>" + data;
        }
    }
}

static Result<std::string> readLevelData(asp::fs::Path const& path) {
    auto extension = path.extension();

    if (extension == ".gmd") {
        auto result = file::readString(path);
        if (!result) {
            return Err("Unable to read file: {}", result.unwrapErr());
        }
        return Ok(std::move(result).unwrap());
    }

    if (extension == ".lvl") {
        auto readResult = file::readBinary(path);
        if (!readResult) {
            return Err("Unable to read file: {}", readResult.unwrapErr());
        }

        auto compressed = std::move(readResult).unwrap();
        if (compressed.empty()) {
            return Err("The selected .lvl file is empty.");
        }

        unsigned char* uncompressed = nullptr;
        auto size = ZipUtils::ccInflateMemory(
            compressed.data(),
            static_cast<unsigned int>(compressed.size()),
            &uncompressed
        );

        if (!size || !uncompressed) {
            return Err("Unable to decompress this .lvl file.");
        }

        std::string data(
            reinterpret_cast<char const*>(uncompressed),
            static_cast<size_t>(size)
        );
        std::free(uncompressed);
        return Ok(std::move(data));
    }

    if (extension == ".gmd2") {
        auto unzipResult = file::Unzip::create(path);
        if (!unzipResult) {
            return Err("Unable to open .gmd2 archive: {}", unzipResult.unwrapErr());
        }

        auto unzip = std::move(unzipResult).unwrap();
        auto levelResult = unzip.extract("level.data");
        if (!levelResult) {
            return Err("The .gmd2 archive has no readable level.data: {}", levelResult.unwrapErr());
        }

        auto bytes = std::move(levelResult).unwrap();
        return Ok(std::string(bytes.begin(), bytes.end()));
    }

    return Err("Unsupported file type. Choose a .gmd, .gmd2, or .lvl level file.");
}

static Result<GJGameLevel*> importLevel(asp::fs::Path const& path) {
    auto dataResult = readLevelData(path);
    if (!dataResult) {
        return Err("{}", dataResult.unwrapErr());
    }

    auto data = std::move(dataResult).unwrap();
    normalizePlist(data);

    auto dictionary = std::make_unique<DS_Dictionary>();
    if (!dictionary->loadRootSubDictFromString(data)) {
        return Err("The selected file is not valid Geometry Dash level data.");
    }

    dictionary->stepIntoSubDictWithKey("root");

    auto level = GJGameLevel::create();
    if (!level) {
        return Err("Geometry Dash could not create a level object.");
    }

    level->dataLoaded(dictionary.get());
    level->m_isEditable = true;
    level->m_levelType = GJLevelType::Editor;
    level->m_stars = 0;
    level->m_demon = 0;
    level->m_dailyID = 0;
    level->m_gauntletLevel = false;
    level->m_gauntletLevel2 = false;

    // Compatibility with level files created before the modern k4 field.
    if (!level->m_levelString.size()) {
        level->m_levelString = dictionary->getStringForKey("k4");
    }

    return Ok(level);
}

static void importSelectedLevels(std::vector<asp::fs::Path> const& paths) {
    if (paths.empty()) return;

    size_t imported = 0;
    std::vector<std::string> errors;

    for (auto const& path : paths) {
        auto result = importLevel(path);
        if (!result) {
            errors.push_back(fmt::format("{}: {}", path.filename().value_or("level file").string(), result.unwrapErr()));
            continue;
        }

        LocalLevelManager::get()->m_localLevels->insertObject(result.unwrap(), 0);
        ++imported;
    }

    if (imported > 0) {
        auto scene = CCScene::create();
        auto browser = LevelBrowserLayer::create(
            GJSearchObject::create(SearchType::MyLevels)
        );
        scene->addChild(browser);
        CCDirector::sharedDirector()->replaceScene(
            CCTransitionFade::create(.35f, scene)
        );
    }

    auto message = fmt::format(
        "Imported {} level{}.",
        imported,
        imported == 1 ? "" : "s"
    );

    if (!errors.empty()) {
        message += fmt::format("\n{} file{} could not be imported:", errors.size(), errors.size() == 1 ? "" : "s");
        for (size_t i = 0; i < errors.size() && i < 3; ++i) {
            message += "\n- " + errors[i];
        }
        if (errors.size() > 3) {
            message += fmt::format("\n- And {} more.", errors.size() - 3);
        }
    }

    FLAlertLayer::create("GD Level Importer", message, "OK")->show();
}

struct $modify(LevelImporterLayer, LevelBrowserLayer) {
    struct Fields {
        async::TaskHolder<file::PickManyResult> importTask;
    };

    void onImport(CCObject*) {
        m_fields->importTask.spawn(
            file::pickMany(IMPORT_OPTIONS),
            [](file::PickManyResult result) {
                if (!result) {
                    FLAlertLayer::create(
                        "Import failed",
                        fmt::format("Unable to open the iOS Files picker: {}", result.unwrapErr()),
                        "OK"
                    )->show();
                    return;
                }

                importSelectedLevels(std::move(result).unwrap());
            }
        );
    }

    $override
    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search)) {
            return false;
        }

        // Keep the button on My Levels only: this mod imports levels, not lists.
        if (search->m_searchType == SearchType::MyLevels) {
            if (auto menu = this->getChildByID("new-level-menu")) {
                auto label = CCLabelBMFont::create("IMPORT", "goldFont.fnt");
                label->setScale(.55f);

                auto button = CCMenuItemSpriteExtra::create(
                    label,
                    this,
                    menu_selector(LevelImporterLayer::onImport)
                );
                button->setID("level-importer.import-button");
                menu->addChild(button);
                menu->updateLayout();
            }
        }

        return true;
    }
};
