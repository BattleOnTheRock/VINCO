// The closed lists of FORMAT.md, as the menu has them: menu/fault_steps.h and kOwnMods in menu/mod_grants.h. A report with any other word is refused
// for good, so the server has to know a new word before the version that sends it is opened: test.mjs compares this file with those two.
// Never take a word out while a version that has it is open. One too many does no harm.
export const MODS = ("air-service arena better-life big-jobs bounty cases chaos city-careers city-hack city-jobs collector come-back courier crew doors film firefights harbour hit-reactions match-day my-boat my-plane outbreak partner pet " +
  "photo-mode police-duty probe riddles sandbox-guns speed-records street-race taxi train-driver").split(" ");
export const GUARDS = ("menu-script left-behind character-height uniforms customize-weapon guards-stand throw-people training impact-effect wide-view weather rear-camera game-texts bank garage " +
  "save-builder own-radio game-map car-parts own-look foreign-plugin launch-screen map-names").split(" ");
export const STUDIOS = "vehicle weapon character wardrobe inspector".split(" ");
export const PAGES = ("home other me-vitals me-moves me-wanted me-look me-view inventory-weapons inventory-workshop inventory-items-money vehicle-this-vehicle vehicle-handling vehicle-garage " +
  "vehicle-workshop travel-go-to travel-places people-nearby people-crowd people-bodyguards world-time-weather world-city world-build world-story research-discovery research-libraries " +
  "research-explorer research-signals research-known-gaps mods-library mods-built-in settings-menu settings-labs settings-system settings-about settings-release-test").split(" ");
/** Steps that stand alone, and those with ":" and a word of a list behind it. "row:" with its eight hex letters is in reports.mjs. */
export const STEPS = ("menu-start launch-screen launch-closed menu-open menu-closed row-own mod-on-foreign mod-off-foreign mods-loaded enter-car enter-bike enter-boat enter-plane enter-heli enter-other " +
  "leave-vehicle mission-begin mission-end load film pause play death arrest other-character stars-up stars-down teleport made-vehicle made-person made-object model-change outfit-change garage " +
  "game-save weather-set time-set studio-closed release-test release-test-end").split(" ");
export const STEPS_WITH = { page: PAGES, studio: STUDIOS, "mod-row": MODS, "mod-on": MODS, "mod-off": MODS };
