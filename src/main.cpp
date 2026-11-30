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
        size_t imported = 0;

        for (auto const& path : paths) {
            if (getGmdFileKind(path) != GmdFileKind::Level) {
                FLAlertLayer::create(
                    "Import Failed",
                    fmt::format("'<cp>{}</c>' is not a supported level file.", path),
                    "OK"
                )->show();
                continue;
            }

            auto result = gmd::importGmdAsLevel(path);
            if (!result) {
                FLAlertLayer::create("Import Failed", result.unwrapErr(), "OK")->show();
                continue;
            }

            LocalLevelManager::get()->m_localLevels->insertObject(result.unwrap(), 0);
            ++imported;
        }

        if (imported == 0) return;

        auto scene = CCScene::create();
        auto layer = LevelBrowserLayer::create(
            GJSearchObject::create(SearchType::MyLevels)
        );
        scene->addChild(layer);
        CCDirector::sharedDirector()->replaceScene(
            CCTransitionFade::create(.35f, scene)
        );
    }

    void onImportLevels(CCObject*) {
        m_fields->importListener.spawn(
            file::pickMany(IMPORT_PICK_OPTIONS),
            [](file::PickManyResult result) {
                if (result.isOk()) {
                    importFiles(std::move(result).unwrap());
                }
                else {
                    FLAlertLayer::create("Import Cancelled", result.unwrapErr(), "OK")->show();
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
                "file.png"_spr, .85f,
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
