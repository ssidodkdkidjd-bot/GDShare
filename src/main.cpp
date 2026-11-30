#include <Geode/Loader.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/modify/IDManager.hpp>
#include <Geode/utils/async.hpp>
#include <hjfod.gmd-api/include/GMD.hpp>

using namespace geode::prelude;
using namespace gmd;

// This mod intentionally provides one feature only: importing local level files.
static const file::FilePickOptions IMPORT_PICK_OPTIONS {
    std::nullopt,
    {
        {
            "Geometry Dash Level Files",
            { "*.gmd", "*.gmd2", "*.lvl" }
        }
    }
};

struct $modify(LevelImportLayer, LevelBrowserLayer) {
    struct Fields {
        async::TaskHolder<file::PickManyResult> importListener;
    };

    static void importFiles(std::vector<asp::fs::Path> const& paths) {
        if (paths.empty()) return;

        size_t imported = 0;
        std::vector<std::string> errors;

        for (auto const& path : paths) {
            if (getGmdFileKind(path) != GmdFileKind::Level) {
                errors.push_back(fmt::format("{}: unsupported file type", path.string()));
                continue;
            }

            auto result = gmd::importGmdAsLevel(path);
            if (!result) {
                errors.push_back(fmt::format("{}: {}", path.string(), result.unwrapErr()));
                continue;
            }

            LocalLevelManager::get()->m_localLevels->insertObject(result.unwrap(), 0);
            ++imported;
        }

        if (imported == 0) {
            if (!errors.empty()) {
                std::string message;
                for (auto const& error : errors) message += error + "\\n";
                FLAlertLayer::create("Import Failed", message, "OK")->show();
            }
            return;
        }

        auto scene = CCScene::create();
        auto layer = LevelBrowserLayer::create(
            GJSearchObject::create(SearchType::MyLevels)
        );
        scene->addChild(layer);
        CCDirector::sharedDirector()->replaceScene(
            CCTransitionFade::create(.35f, scene)
        );

        if (!errors.empty()) {
            std::string message = fmt::format("{} level(s) imported. Some files were skipped:\\n", imported);
            for (auto const& error : errors) message += error + "\\n";
            FLAlertLayer::create("Import Finished", message, "OK")->show();
        }
    }

    void onImportLevels(CCObject*) {
        m_fields->importListener.spawn(
            file::pickMany(IMPORT_PICK_OPTIONS),
            [](file::PickManyResult result) {
                if (result.isOk()) {
                    importFiles(std::move(result).unwrap());
                }
                else {
                    FLAlertLayer::create("Import Failed", result.unwrapErr(), "OK")->show();
                }
            }
        );
    }

    $override
    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search))
            return false;

        if (search->m_searchType != SearchType::MyLevels)
            return true;

        auto menu = this->getChildByID("new-level-menu");
        if (!menu)
            return true;

        auto importButton = CCMenuItemSpriteExtra::create(
            CircleButtonSprite::createWithSpriteFrameName(
                "import.png"_spr, .85f,
                CircleBaseColor::Pink,
                CircleBaseSize::Big
            ),
            this,
            menu_selector(LevelImportLayer::onImportLevels)
        );
        importButton->setID("import-level-button"_spr);
        menu->addChild(importButton);
        menu->updateLayout();

        return true;
    }
};
