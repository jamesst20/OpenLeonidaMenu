#include "ol/vehicle_list.hpp"

#include "core/list.hpp"
#include "core/name.hpp"
#include "ol/game_text.hpp"
#include "ol/hash.hpp"

namespace ol {

namespace {

/* Most vehicles have a text and a picture that are named after their model. */
struct Entry : VehicleInfo {
    constexpr Entry(VehicleModel model, VehicleKind kind, const char *englishName, const char *modelName)
        : VehicleInfo{
              .model = model,
              .englishName = englishName,
              .picture = {.name = hashOf(Name("grid_sml_l_veh_", modelName).text)},
              .textKey = textKeyOf(Name("vehiclespec_", modelName, "_base_spec_item").text),
              .kind = kind,
          } {}

    [[nodiscard]] constexpr Entry withPicture(const char *name) const {
        Entry copy = *this;
        copy.picture.name = hashOf(Name("grid_sml_l_veh_", name).text);
        return copy;
    }

    [[nodiscard]] constexpr Entry withoutPicture() const {
        Entry copy = *this;
        copy.picture = {};
        return copy;
    }

    [[nodiscard]] constexpr Entry withText(uint32_t key) const {
        Entry copy = *this;
        copy.textKey = key;
        return copy;
    }

    /* Where the game has no name, or the same one for several. */
    [[nodiscard]] constexpr Entry withoutText() const { return withText(0); }
};

constexpr VehicleInfo vehicles[] = {
    Entry(VehicleModel::Cheetah95, VehicleKind::Super, "'95 Cheetah", "cheetah2"),
    Entry(VehicleModel::Emerus, VehicleKind::Super, "Emerus", "emerus"),
    Entry(VehicleModel::Furia, VehicleKind::Super, "Furia", "furia"),
    Entry(VehicleModel::Infernus96, VehicleKind::Super, "'96 Infernus", "infernus2"),
    Entry(VehicleModel::Tempesta, VehicleKind::Super, "Tempesta", "tempesta"),
    Entry(VehicleModel::Thrax, VehicleKind::Super, "Thrax", "thrax"),
    Entry(VehicleModel::Vitello, VehicleKind::Super, "Vitello", "vitello"),
    Entry(VehicleModel::Zorrusso, VehicleKind::Super, "Zorrusso", "zorrusso"),
    Entry(VehicleModel::Drafter8F, VehicleKind::Sports, "8F Drafter", "drafter"),
    Entry(VehicleModel::Banshee, VehicleKind::Sports, "Banshee", "banshee"),
    Entry(VehicleModel::Carbonizzare, VehicleKind::Sports, "Carbonizzare", "carbonizzare"),
    Entry(VehicleModel::Comet88, VehicleKind::Sports, "'88 Comet", "cometretro").withPicture("comet_retro"),
    Entry(VehicleModel::CometS2, VehicleKind::Sports, "Comet S2", "comet7").withPicture("sport_comet7"),
    Entry(VehicleModel::Coquette64, VehicleKind::Sports, "'64 Coquette", "coquette2"),
    Entry(VehicleModel::Coquette, VehicleKind::Sports, "Coquette", "coquette"),
    Entry(VehicleModel::CoquetteD10, VehicleKind::Sports, "Coquette D10", "coquette4"),
    Entry(VehicleModel::Elegy90, VehicleKind::Sports, "'90 Elegy", "elegy"),
    Entry(VehicleModel::Growler, VehicleKind::Sports, "Growler", "growler"),
    Entry(VehicleModel::ItaliRSX, VehicleKind::Sports, "Itali RSX", "italirsx").withPicture("itali_rsx"),
    Entry(VehicleModel::Jugular, VehicleKind::Sports, "Jugular", "jugular"),
    Entry(VehicleModel::MambaGT64, VehicleKind::Sports, "'64 Mamba GT", "mambagt"),
    Entry(VehicleModel::Neon, VehicleKind::Sports, "Neon", "neon"),
    Entry(VehicleModel::Paragon, VehicleKind::Sports, "Paragon", "paragon"),
    Entry(VehicleModel::Penumbra, VehicleKind::Sports, "Penumbra", "penumbra"),
    Entry(VehicleModel::SchafterV12, VehicleKind::Sports, "Schafter V12", "schafter3"),
    Entry(VehicleModel::Sultan, VehicleKind::Sports, "Sultan", "sultan"),
    Entry(VehicleModel::Bobcat500Y55, VehicleKind::Muscle, "'55 Bobcat 500", "declasse500"),
    Entry(VehicleModel::Buccaneer65, VehicleKind::Muscle, "'65 Buccaneer", "buccaneer"),
    Entry(VehicleModel::Chino65, VehicleKind::Muscle, "'65 Chino", "chino"),
    Entry(VehicleModel::Devanity59, VehicleKind::Muscle, "'59 Devanity", "devanity"),
    Entry(VehicleModel::Deviant72, VehicleKind::Muscle, "'72 Deviant", "deviant"),
    Entry(VehicleModel::Dominator65, VehicleKind::Muscle, "'65 Dominator", "dominatorclassic"),
    Entry(VehicleModel::Dominator, VehicleKind::Muscle, "Dominator", "dominator"),
    Entry(VehicleModel::DominatorGT, VehicleKind::Muscle, "Dominator GT", "dominator9"),
    Entry(VehicleModel::GauntletCustom69, VehicleKind::Muscle, "'69 Gauntlet Custom", "gauntlet5")
        .withPicture("gauntlet_classic"),
    Entry(VehicleModel::GauntletHellfire, VehicleKind::Muscle, "Gauntlet Hellfire", "gauntlet4"),
    Entry(VehicleModel::Hermes50, VehicleKind::Muscle, "'50 Hermes", "hermes"),
    Entry(VehicleModel::Hustler32, VehicleKind::Muscle, "'32 Hustler", "hustler"),
    Entry(VehicleModel::Lasso90, VehicleKind::Muscle, "'90 Lasso", "lasso"),
    Entry(VehicleModel::Manana77, VehicleKind::Muscle, "'77 Manana", "manana"),
    Entry(VehicleModel::Parkland71, VehicleKind::Muscle, "'71 Parkland", "parkland"),
    Entry(VehicleModel::Phoenix77, VehicleKind::Muscle, "'77 Phoenix", "phoenix"),
    Entry(VehicleModel::Ruiner82, VehicleKind::Muscle, "'82 Ruiner", "ruiner"),
    Entry(VehicleModel::Slamvan56, VehicleKind::Muscle, "'56 Slamvan", "slamvan"),
    Entry(VehicleModel::Stallion68, VehicleKind::Muscle, "'68 Stallion", "stallion"),
    Entry(VehicleModel::Stanier55, VehicleKind::Muscle, "'55 Stanier", "stanier55"),
    Entry(VehicleModel::Transgressor67, VehicleKind::Muscle, "'67 Transgressor", "transgressor"),
    Entry(VehicleModel::TulipM100Y78, VehicleKind::Muscle, "'78 Tulip M-100", "tulip2").withPicture("sport_tulip2"),
    Entry(VehicleModel::Vamos74, VehicleKind::Muscle, "'74 Vamos", "vamos"),
    Entry(VehicleModel::Vectre, VehicleKind::Muscle, "Vectre", "vectre"),
    Entry(VehicleModel::APOC, VehicleKind::Coupe, "APOC", "zion2"),
    Entry(VehicleModel::Cypher, VehicleKind::Coupe, "Cypher", "cypher"),
    Entry(VehicleModel::DominatorASP, VehicleKind::Coupe, "Dominator ASP", "dominator7"),
    Entry(VehicleModel::FR36, VehicleKind::Coupe, "FR36", "fr36"),
    Entry(VehicleModel::KitCar, VehicleKind::Coupe, "Kit Car", "wymankitcar")
        .withPicture("wyman_kitcar")
        .withText(0x7ba67316),
    Entry(VehicleModel::PenumbraFF97, VehicleKind::Coupe, "'97 Penumbra FF", "penumbraff"),
    Entry(VehicleModel::Sentinel85, VehicleKind::Coupe, "'85 Sentinel", "sentinelclassic2"),
    Entry(VehicleModel::VigeroZX, VehicleKind::Coupe, "Vigero ZX", "vigero3"),
    Entry(VehicleModel::WindsorDrop, VehicleKind::Coupe, "Windsor Drop", "windsor2"),
    Entry(VehicleModel::Animus, VehicleKind::Sedan, "Animus", "animus"),
    Entry(VehicleModel::AsteropeGZ, VehicleKind::Sedan, "Asterope GZ", "asterope2"),
    Entry(VehicleModel::Bogan, VehicleKind::Sedan, "Bogan", "bogan"),
    Entry(VehicleModel::Buffalo07, VehicleKind::Sedan, "'07 Buffalo", "buffalo"),
    Entry(VehicleModel::Buffalo19, VehicleKind::Sedan, "'19 Buffalo", "buffalo6"),
    Entry(VehicleModel::ChavosXS, VehicleKind::Sedan, "Chavos XS", "chavosxs"),
    Entry(VehicleModel::Emperor85, VehicleKind::Sedan, "'85 Emperor", "emperor"),
    Entry(VehicleModel::Feroci98, VehicleKind::Sedan, "'98 Feroci", "feroci"),
    Entry(VehicleModel::Greta, VehicleKind::Sedan, "Greta", "greta"),
    Entry(VehicleModel::Grouse92, VehicleKind::Sedan, "'92 Grouse", "grouse"),
    Entry(VehicleModel::Impaler20, VehicleKind::Sedan, "'20 Impaler", "meritlx"),
    Entry(VehicleModel::Impaler80, VehicleKind::Sedan, "'80 Impaler", "impaler6"),
    Entry(VehicleModel::ImpalerSZ95, VehicleKind::Sedan, "'95 Impaler SZ", "impaler5"),
    Entry(VehicleModel::Intruder, VehicleKind::Sedan, "Intruder", "intruder"),
    Entry(VehicleModel::Lowline, VehicleKind::Sedan, "Lowline", "lowline"),
    Entry(VehicleModel::PMP700, VehicleKind::Sedan, "PMP 700", "pmp700"),
    Entry(VehicleModel::Primo, VehicleKind::Sedan, "Primo", "primo"),
    Entry(VehicleModel::Raiden, VehicleKind::Sedan, "Raiden", "raiden"),
    Entry(VehicleModel::SchafterS, VehicleKind::Sedan, "Schafter S", "schafters"),
    Entry(VehicleModel::Stanier98, VehicleKind::Sedan, "'98 Stanier", "stanier"),
    Entry(VehicleModel::StanierG2, VehicleKind::Sedan, "Stanier G2", "stanierg2"),
    Entry(VehicleModel::Sugoi, VehicleKind::Sedan, "Sugoi", "sugoi"),
    Entry(VehicleModel::Sungrazer61, VehicleKind::Sedan, "'61 Sungrazer", "sungrazer"),
    Entry(VehicleModel::TailgaterS, VehicleKind::Sedan, "Tailgater S", "tailgater2"),
    Entry(VehicleModel::Transient, VehicleKind::Sedan, "Transient", "willard"),
    Entry(VehicleModel::Tulip72, VehicleKind::Sedan, "'72 Tulip", "tulip"),
    Entry(VehicleModel::VSTR, VehicleKind::Sedan, "V-STR", "vstr"),
    Entry(VehicleModel::Woodland85, VehicleKind::Sedan, "'85 Woodland", "woodland"),
    Entry(VehicleModel::Akane, VehicleKind::Compact, "Akane", "akane"),
    Entry(VehicleModel::Arcturus93, VehicleKind::Compact, "'93 Arcturus", "arcturus"),
    Entry(VehicleModel::Blista85, VehicleKind::Compact, "'85 Blista", "blista2"),
    Entry(VehicleModel::Futo85, VehicleKind::Compact, "'85 Futo", "futo"),
    Entry(VehicleModel::Schutzen, VehicleKind::Compact, "Schutzen", "schutzen"),
    Entry(VehicleModel::Aleutian, VehicleKind::Suv, "Aleutian", "aleutian"),
    Entry(VehicleModel::Allander, VehicleKind::Suv, "Allander", "allander"),
    Entry(VehicleModel::Astron, VehicleKind::Suv, "Astron", "astron"),
    Entry(VehicleModel::Baller, VehicleKind::Suv, "Baller", "baller2"),
    Entry(VehicleModel::BallerSTD, VehicleKind::Suv, "Baller ST-D", "baller8").withPicture("suv_baller8"),
    Entry(VehicleModel::CavalcadeXL, VehicleKind::Suv, "Cavalcade XL", "cavalcade3"),
    Entry(VehicleModel::Dorado00, VehicleKind::Suv, "Dorado '00", "dorado"),
    Entry(VehicleModel::Dubsta, VehicleKind::Suv, "Dubsta", "dubsta"),
    Entry(VehicleModel::Granger, VehicleKind::Suv, "Granger", "granger"),
    Entry(VehicleModel::Granger3600LX, VehicleKind::Suv, "Granger 3600LX", "granger3600lx"),
    Entry(VehicleModel::GresleyXT, VehicleKind::Suv, "Gresley XT", "gresleyxt"),
    Entry(VehicleModel::Hellion95, VehicleKind::Suv, "'95 Hellion", "hellion"),
    Entry(VehicleModel::Jubilee, VehicleKind::Suv, "Jubilee", "jubilee"),
    Entry(VehicleModel::LandstalkerXL, VehicleKind::Suv, "Landstalker XL", "landstalker2"),
    Entry(VehicleModel::Mesa, VehicleKind::Suv, "Mesa", "mesa"),
    Entry(VehicleModel::Montagne, VehicleKind::Suv, "Montagne", "montagne"),
    Entry(VehicleModel::MontagneXL, VehicleKind::Suv, "Montagne XL", "montagnexl"),
    Entry(VehicleModel::ReblaGTS, VehicleKind::Suv, "Rebla GTS", "reblagts"),
    Entry(VehicleModel::Riata70, VehicleKind::Suv, "'70 Riata", "riataclassic"),
    Entry(VehicleModel::Toros, VehicleKind::Suv, "Toros", "toros"),
    Entry(VehicleModel::Vivanite, VehicleKind::Suv, "Vivanite", "vivanite"),
    Entry(VehicleModel::XLS, VehicleKind::Suv, "XLS", "xls"),
    Entry(VehicleModel::Bison, VehicleKind::Pickup, "Bison", "bison"),
    Entry(VehicleModel::Bison1800, VehicleKind::Pickup, "Bison 1800", "bison1800"),
    Entry(VehicleModel::Bison3800, VehicleKind::Pickup, "Bison 3800", "bison3800"),
    Entry(VehicleModel::Bison900Y95, VehicleKind::Pickup, "'95 Bison 900", "bison900"),
    Entry(VehicleModel::BobcatXL84, VehicleKind::Pickup, "'84 Bobcat XL", "bobcatxl"),
    Entry(VehicleModel::Caracara4x4, VehicleKind::Pickup, "Caracara 4x4", "caracara4x4"),
    Entry(VehicleModel::Contender, VehicleKind::Pickup, "Contender", "contender"),
    Entry(VehicleModel::Ganado70, VehicleKind::Pickup, "'70 Ganado", "ganado"),
    Entry(VehicleModel::MontagnePickup, VehicleKind::Pickup, "Montagne Pickup", "montagnepu"),
    Entry(VehicleModel::Picador72, VehicleKind::Pickup, "'72 Picador", "picador"),
    Entry(VehicleModel::Rancher86, VehicleKind::Pickup, "'86 Rancher", "rancher"),
    Entry(VehicleModel::Rebel84, VehicleKind::Pickup, "'84 Rebel", "rebel"),
    Entry(VehicleModel::Reclaimer70, VehicleKind::Pickup, "'70 Reclaimer", "reclaimerclassic"),
    Entry(VehicleModel::Reclaimer, VehicleKind::Pickup, "Reclaimer", "reclaimer"),
    Entry(VehicleModel::Riata, VehicleKind::Pickup, "Riata", "riata"),
    Entry(VehicleModel::SandkingXL, VehicleKind::Pickup, "Sandking XL", "sandking_4dr"),
    Entry(VehicleModel::SandkingXT, VehicleKind::Pickup, "Sandking XT", "sandkingxt"),
    Entry(VehicleModel::Walton81, VehicleKind::Pickup, "'81 Walton", "walton"),
    Entry(VehicleModel::Yosemite67, VehicleKind::Pickup, "'67 Yosemite", "yosemite"),
    Entry(VehicleModel::Yosemite1500, VehicleKind::Pickup, "Yosemite 1500", "yosemite1500"),
    Entry(VehicleModel::Bandito77, VehicleKind::OffRoad, "'77 Bandito", "bandito"),
    Entry(VehicleModel::Bison95, VehicleKind::OffRoad, "'95 Bison", "bison4"),
    Entry(VehicleModel::Blast, VehicleKind::OffRoad, "Blast", "blast"),
    Entry(VehicleModel::Crawler82, VehicleKind::OffRoad, "'82 Crawler", "crawler"),
    Entry(VehicleModel::DominatorBuggy67, VehicleKind::OffRoad, "'67 Dominator Buggy", "dominatorbuggy"),
    Entry(VehicleModel::Injection73, VehicleKind::OffRoad, "'73 Injection", "bfinjection4"),
    Entry(VehicleModel::Kamacho, VehicleKind::OffRoad, "Kamacho", "kamacho"),
    Entry(VehicleModel::Marshall20, VehicleKind::OffRoad, "'20 Marshall", "marshall"),
    Entry(VehicleModel::Outlaw, VehicleKind::OffRoad, "Outlaw", "outlaw"),
    Entry(VehicleModel::StreetBlazer, VehicleKind::OffRoad, "Street Blazer", "blazer4"),
    Entry(VehicleModel::SwampBlaster, VehicleKind::OffRoad, "Swamp Blaster", "swamp"),
    Entry(VehicleModel::Verus, VehicleKind::OffRoad, "Verus", "verus"),
    Entry(VehicleModel::Boxville, VehicleKind::Van, "Boxville", "boxville"),
    Entry(VehicleModel::Burrito98, VehicleKind::Van, "'98 Burrito", "burrito"),
    Entry(VehicleModel::Moocher83, VehicleKind::Van, "'83 Moocher", "moocher"),
    Entry(VehicleModel::Rumpo, VehicleKind::Van, "Rumpo", "rumpo"),
    Entry(VehicleModel::Shifter, VehicleKind::Van, "Shifter", "shifter"),
    Entry(VehicleModel::Shuttle, VehicleKind::Van, "Shuttle", "shuttle"),
    Entry(VehicleModel::Sojourn, VehicleKind::Van, "Sojourn", "minivan"),
    Entry(VehicleModel::Speedo, VehicleKind::Van, "Speedo", "speedo"),
    Entry(VehicleModel::Spritz, VehicleKind::Van, "Spritz", "spritz"),
    Entry(VehicleModel::Youga74, VehicleKind::Van, "'74 Youga", "youga2"),
    Entry(VehicleModel::YougaXL79, VehicleKind::Van, "'79 Youga XL", "yougaxl"),
    Entry(VehicleModel::AlvinoV1, VehicleKind::Motorcycle, "Alvino V1", "alvinov1"),
    Entry(VehicleModel::Aphid, VehicleKind::Motorcycle, "Aphid", "aphid"),
    Entry(VehicleModel::Avarus, VehicleKind::Motorcycle, "Avarus", "avarus"),
    Entry(VehicleModel::CarbonRS, VehicleKind::Motorcycle, "Carbon RS", "carbonrs"),
    Entry(VehicleModel::Cliffhanger72, VehicleKind::Motorcycle, "'72 Cliffhanger", "cliffhanger"),
    Entry(VehicleModel::DoubleT03, VehicleKind::Motorcycle, "'03 Double-T", "double"),
    Entry(VehicleModel::Enduro72, VehicleKind::Motorcycle, "'72 Enduro", "enduro"),
    Entry(VehicleModel::Esskey, VehicleKind::Motorcycle, "Esskey", "esskey"),
    Entry(VehicleModel::FCR1000, VehicleKind::Motorcycle, "FCR 1000", "fcr"),
    Entry(VehicleModel::Lectro, VehicleKind::Motorcycle, "Lectro", "lectro"),
    Entry(VehicleModel::Manchez, VehicleKind::Motorcycle, "Manchez", "manchez"),
    Entry(VehicleModel::Nightblade, VehicleKind::Motorcycle, "Nightblade", "nightblade2"),
    Entry(VehicleModel::Nimbe, VehicleKind::Motorcycle, "Nimbe", "nimbe"),
    Entry(VehicleModel::Pulsebike, VehicleKind::Motorcycle, "Pulsebike", "pulsebike").withoutPicture(),
    Entry(VehicleModel::Ragno, VehicleKind::Motorcycle, "Ragno", "ragno"),
    Entry(VehicleModel::Sanchez, VehicleKind::Motorcycle, "Sanchez", "sanchez"),
    Entry(VehicleModel::SFB1000, VehicleKind::Motorcycle, "SFB 1000", "sfb1000"),
    Entry(VehicleModel::Sovereign107, VehicleKind::Motorcycle, "Sovereign 107", "sovereign107"),
    Entry(VehicleModel::ZombieBobber, VehicleKind::Motorcycle, "Zombie Bobber", "zombieb"),
    Entry(VehicleModel::Aerobike, VehicleKind::Bicycle, "Aerobike", "tribike"),
    Entry(VehicleModel::BMX, VehicleKind::Bicycle, "BMX", "bmx"),
    Entry(VehicleModel::Cruiser, VehicleKind::Bicycle, "Cruiser", "cruiser"),
    Entry(VehicleModel::Crusher, VehicleKind::Bicycle, "Crusher", "crusher"),
    Entry(VehicleModel::Erode, VehicleKind::Bicycle, "Erode", "erode"),
    Entry(VehicleModel::FANE, VehicleKind::Bicycle, "FAN-E", "eboost"),
    Entry(VehicleModel::Lombike, VehicleKind::Bicycle, "Lombike", "lombike"),
    Entry(VehicleModel::Scorcher, VehicleKind::Bicycle, "Scorcher", "scorcher"),
    Entry(VehicleModel::Benson97, VehicleKind::Truck, "'97 Benson", "benson"),
    Entry(VehicleModel::Biff, VehicleKind::Truck, "Biff", "biff"),
    Entry(VehicleModel::GuardianTX2, VehicleKind::Truck, "Guardian TX2", "guardiantx2"),
    Entry(VehicleModel::Hauler, VehicleKind::Truck, "Hauler", "hauler"),
    Entry(VehicleModel::Iota, VehicleKind::Truck, "Iota", "iota"),
    Entry(VehicleModel::Journey78, VehicleKind::Truck, "'78 Journey", "journey"),
    Entry(VehicleModel::MB210, VehicleKind::Truck, "MB2-10", "mb210"),
    Entry(VehicleModel::Mule, VehicleKind::Truck, "Mule", "mule"),
    Entry(VehicleModel::Packer, VehicleKind::Truck, "Packer", "packer"),
    Entry(VehicleModel::PhantomCustom81, VehicleKind::Truck, "'81 Phantom Custom", "phantom3"),
    Entry(VehicleModel::Rubble, VehicleKind::Truck, "Rubble", "rubble"),
    Entry(VehicleModel::Tipper, VehicleKind::Truck, "Tipper", "tiptruck"),
    Entry(VehicleModel::Wastelander, VehicleKind::Truck, "Wastelander", "wastelander"),
    Entry(VehicleModel::AirportBus, VehicleKind::Service, "Airport Bus", "airbus"),
    Entry(VehicleModel::Airtug, VehicleKind::Service, "Airtug", "airtug"),
    Entry(VehicleModel::B3000Excavator, VehicleKind::Service, "B3000 Excavator", "digger").withPicture("digger_bucket"),
    Entry(VehicleModel::Boomazoom, VehicleKind::Service, "Boomazoom", "mobilityscooter"),
    Entry(VehicleModel::Bulldozer, VehicleKind::Service, "Bulldozer", "bulldozer"),
    Entry(VehicleModel::Bus, VehicleKind::Service, "Bus", "bus2"),
    Entry(VehicleModel::Caddy82, VehicleKind::Service, "'82 Caddy", "caddy2"),
    Entry(VehicleModel::Caddy, VehicleKind::Service, "Caddy", "caddy"),
    Entry(VehicleModel::CR5013, VehicleKind::Service, "CR5013", "crane"),
    Entry(VehicleModel::Dashound, VehicleKind::Service, "Dashound", "coach"),
    Entry(VehicleModel::Dump, VehicleKind::Service, "Dump", "dump"),
    Entry(VehicleModel::Fieldmaster99, VehicleKind::Service, "'99 Fieldmaster", "tractor2"),
    Entry(VehicleModel::FurrowTC2350, VehicleKind::Service, "Furrow TC 2350", "furrowtc2350"),
    Entry(VehicleModel::Golfer32, VehicleKind::Service, "'32 Golfer", "golfcarthotrod"),
    Entry(VehicleModel::Lifta, VehicleKind::Service, "Lifta", "forklift"),
    Entry(VehicleModel::Mucker, VehicleKind::Service, "Mucker", "muckspreader").withoutPicture(),
    Entry(VehicleModel::RentalBus, VehicleKind::Service, "Rental Bus", "rentalbus"),
    Entry(VehicleModel::Ripley, VehicleKind::Service, "Ripley", "ripley"),
    Entry(VehicleModel::Sprayer, VehicleKind::Service, "Sprayer", "sprayer").withoutPicture(),
    Entry(VehicleModel::Spreader, VehicleKind::Service, "Spreader", "spreader").withoutPicture(),
    Entry(VehicleModel::Stockade99, VehicleKind::Service, "'99 Stockade", "stockade"),
    Entry(VehicleModel::TacoVan, VehicleKind::Service, "Taco Van", "taco")
        .withPicture("taco_truck")
        .withText(0x1a92cce7),
    Entry(VehicleModel::TH42Telehandler, VehicleKind::Service, "TH42 Telehandler", "telehandler"),
    Entry(VehicleModel::Trotter95, VehicleKind::Service, "'95 Trotter", "trotter"),
    Entry(VehicleModel::Wheelchair, VehicleKind::Service, "Wheelchair", "wheelchair").withoutPicture().withoutText(),
    Entry(VehicleModel::Yankee80, VehicleKind::Service, "'80 Yankee", "towtruck"),
    Entry(VehicleModel::Ambulance, VehicleKind::Emergency, "Ambulance", "ambulance").withoutText(),
    Entry(VehicleModel::Ambulance2, VehicleKind::Emergency, "Ambulance 2", "ambulance2").withoutText(),
    Entry(VehicleModel::Brigade, VehicleKind::Emergency, "Brigade", "brigade"),
    Entry(VehicleModel::PoliceRiot, VehicleKind::Emergency, "Police Riot", "riot"),
    Entry(VehicleModel::Pumper, VehicleKind::Emergency, "Pumper", "firetruk2"),
    Entry(VehicleModel::APC, VehicleKind::Military, "APC", "apc").withoutText(),
    Entry(VehicleModel::Patriot92, VehicleKind::Military, "'92 Patriot", "patriot3"),
    Entry(VehicleModel::RhinoTank, VehicleKind::Military, "Rhino Tank", "rhino"),
    Entry(VehicleModel::Ridgway, VehicleKind::Military, "Ridgway", "ridgway").withoutText(),
    Entry(VehicleModel::Speeder700GT, VehicleKind::Boat, "700 GT", "speeder700gt"),
    Entry(VehicleModel::Airboat09, VehicleKind::Boat, "Airboat 09", "airgator"),
    Entry(VehicleModel::Azure, VehicleKind::Boat, "Azure", "azure"),
    Entry(VehicleModel::Blade500, VehicleKind::Boat, "Blade 500", "blade500"),
    Entry(VehicleModel::Bombora, VehicleKind::Boat, "Bombora", "bombora"),
    Entry(VehicleModel::CB69, VehicleKind::Boat, "CB69", "calder"),
    Entry(VehicleModel::Clarion, VehicleKind::Boat, "Clarion", "clarion"),
    Entry(VehicleModel::Como, VehicleKind::Boat, "Como", "dinghy"),
    Entry(VehicleModel::Cretacean, VehicleKind::Boat, "Cretacean", "cretacean"),
    Entry(VehicleModel::Dibnah, VehicleKind::Boat, "Dibnah", "dibnah"),
    Entry(VehicleModel::Flatdeck, VehicleKind::Boat, "Flatdeck", "flatdeck"),
    Entry(VehicleModel::Fortune, VehicleKind::Boat, "Fortune", "fortune"),
    Entry(VehicleModel::Garda, VehicleKind::Boat, "Garda", "coastguard").withPicture("coastguard_police"),
    Entry(VehicleModel::Hemming85, VehicleKind::Boat, "'85 Hemming", "hemming"),
    Entry(VehicleModel::Hydroblast, VehicleKind::Boat, "Hydroblast", "seashark"),
    Entry(VehicleModel::InflatableFlamingo, VehicleKind::Boat, "Inflatable Flamingo", "inflatableflamingo")
        .withPicture("flamingo"),
    Entry(VehicleModel::InflatableTowring, VehicleKind::Boat, "Inflatable Towring", "inflatabletowring")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::Kayak, VehicleKind::Boat, "Kayak", "kayak"),
    Entry(VehicleModel::L20S, VehicleKind::Boat, "L20S", "skivvy"),
    Entry(VehicleModel::L35P, VehicleKind::Boat, "L35P", "lurepredator"),
    Entry(VehicleModel::Marquis, VehicleKind::Boat, "Marquis", "marquis"),
    Entry(VehicleModel::Nepa, VehicleKind::Boat, "Nepa", "nepa"),
    Entry(VehicleModel::Pontoon, VehicleKind::Boat, "Pontoon", "pontoon"),
    Entry(VehicleModel::Rhode, VehicleKind::Boat, "Rhode", "rhode"),
    Entry(VehicleModel::SeaEnchantress, VehicleKind::Boat, "Sea Enchantress", "seaenchantress"),
    Entry(VehicleModel::Seacab, VehicleKind::Boat, "Seacab", "seacab"),
    Entry(VehicleModel::Sedna, VehicleKind::Boat, "Sedna", "sedna"),
    Entry(VehicleModel::Shasa, VehicleKind::Boat, "Shasa", "shasa"),
    Entry(VehicleModel::Squalo, VehicleKind::Boat, "Squalo", "squalo"),
    Entry(VehicleModel::Tao, VehicleKind::Boat, "Tao", "tao"),
    Entry(VehicleModel::Torlan, VehicleKind::Boat, "Torlan", "torlan").withText(0x64e480bd),
    Entry(VehicleModel::Yakuruna, VehicleKind::Boat, "Yakuruna", "yakuruna"),
    Entry(VehicleModel::Buzzard, VehicleKind::Helicopter, "Buzzard", "buzzard"),
    Entry(VehicleModel::Cargobob, VehicleKind::Helicopter, "Cargobob", "cargobob"),
    Entry(VehicleModel::Crake, VehicleKind::Helicopter, "Crake", "crake"),
    Entry(VehicleModel::DZY200, VehicleKind::Helicopter, "DZY 200", "dzy200").withoutPicture().withoutText(),
    Entry(VehicleModel::DZY80, VehicleKind::Helicopter, "DZY 80", "dzy80").withoutPicture().withoutText(),
    Entry(VehicleModel::Maverick, VehicleKind::Helicopter, "Maverick", "maverick"),
    Entry(VehicleModel::PoliceMaverick, VehicleKind::Helicopter, "Police Maverick", "polmav").withoutPicture(),
    Entry(VehicleModel::SeaSparrow, VehicleKind::Helicopter, "Sea Sparrow", "seasparrow"),
    Entry(VehicleModel::SuperVolito, VehicleKind::Helicopter, "SuperVolito", "supervolito"),
    Entry(VehicleModel::Swift, VehicleKind::Helicopter, "Swift", "swift"),
    Entry(VehicleModel::Valkyrie, VehicleKind::Helicopter, "Valkyrie", "valkyrie"),
    Entry(VehicleModel::Volatus, VehicleKind::Helicopter, "Volatus", "volatus"),
    Entry(VehicleModel::Duster300H, VehicleKind::Plane, "300-H", "duster2").withText(0x8c75e61f),
    Entry(VehicleModel::Dodo, VehicleKind::Plane, "Dodo", "dodo"),
    Entry(VehicleModel::Duster, VehicleKind::Plane, "Duster", "duster"),
    Entry(VehicleModel::Jet015A, VehicleKind::Plane, "Jet 015A", "jet2").withText(0x76a6c58c),
    Entry(VehicleModel::Jet020, VehicleKind::Plane, "Jet 020", "jet"),
    Entry(VehicleModel::Mallard, VehicleKind::Plane, "Mallard", "mallard"),
    Entry(VehicleModel::Mammatus, VehicleKind::Plane, "Mammatus", "mammatus"),
    Entry(VehicleModel::Nimbus, VehicleKind::Plane, "Nimbus", "nimbus"),
    Entry(VehicleModel::P996LAZER, VehicleKind::Plane, "P-996 LAZER", "lazer"),
    Entry(VehicleModel::Shamal, VehicleKind::Plane, "Shamal", "shamal"),
    Entry(VehicleModel::Streamer216C, VehicleKind::Plane, "Streamer 216-C", "216cstreamer")
        .withPicture("216c_streamer"),
    Entry(VehicleModel::Airmule, VehicleKind::Train, "Airmule", "airmule").withoutPicture(),
    Entry(VehicleModel::AML205, VehicleKind::Train, "AML 205", "train").withoutPicture(),
    Entry(VehicleModel::AMLC2, VehicleKind::Train, "AML C2", "traincar2").withoutPicture(),
    Entry(VehicleModel::Freight86, VehicleKind::Train, "Freight '86", "freight").withoutPicture(),
    Entry(VehicleModel::FreightCar, VehicleKind::Train, "Freight Car", "freightcar").withoutPicture(),
    Entry(VehicleModel::FreightGrain, VehicleKind::Train, "Freight Grain", "freightgrain").withoutPicture(),
    Entry(VehicleModel::Metromule, VehicleKind::Train, "Metromule", "metromule").withoutPicture(),
    Entry(VehicleModel::Metrotrain, VehicleKind::Train, "Metrotrain", "metrotrain2").withoutPicture(),
    Entry(VehicleModel::Tanker, VehicleKind::Train, "Tanker", "tankercar").withoutPicture(),
    Entry(VehicleModel::AdvertTrailer, VehicleKind::Trailer, "Advert Trailer", "traileradvert").withoutPicture(),
    Entry(VehicleModel::BaggageTrailer, VehicleKind::Trailer, "Baggage Trailer", "trailerbaggage1")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BaggageTrailer2, VehicleKind::Trailer, "Baggage Trailer 2", "trailerbaggage2")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BaleTrailer, VehicleKind::Trailer, "Bale Trailer", "baletrailer").withoutPicture(),
    Entry(VehicleModel::BoatTrailer, VehicleKind::Trailer, "Boat Trailer", "trailerboats1")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BoatTrailer2, VehicleKind::Trailer, "Boat Trailer 2", "trailerboats2")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BoatTrailer3, VehicleKind::Trailer, "Boat Trailer 3", "trailerboats3")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BoatTrailer4, VehicleKind::Trailer, "Boat Trailer 4", "trailerboats4")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BoatTrailer5, VehicleKind::Trailer, "Boat Trailer 5", "trailerboats5")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::BoxTrailer, VehicleKind::Trailer, "Box Trailer", "trailerbox").withoutPicture().withoutText(),
    Entry(VehicleModel::CarTrailer, VehicleKind::Trailer, "Car Trailer", "trailercar").withoutPicture().withoutText(),
    Entry(VehicleModel::ContainerTrailer, VehicleKind::Trailer, "Container Trailer", "traileruld1")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::ContainerTrailer2, VehicleKind::Trailer, "Container Trailer 2", "traileruld2")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::FoodTrailer, VehicleKind::Trailer, "Food Trailer", "trailerfood")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::FreightTrailer, VehicleKind::Trailer, "Freight Trailer", "freighttrailer").withoutPicture(),
    Entry(VehicleModel::FuelTrailer, VehicleKind::Trailer, "Fuel Trailer", "trailerfuel")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::GeneratorTrailer, VehicleKind::Trailer, "Generator Trailer", "trailergenerator")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::GooseneckTrailer, VehicleKind::Trailer, "Gooseneck Trailer", "trailergooseneck")
        .withoutPicture(),
    Entry(VehicleModel::GrainTrailer, VehicleKind::Trailer, "Grain Trailer", "graintrailer").withoutPicture(),
    Entry(VehicleModel::JetFuelTrailer, VehicleKind::Trailer, "Jet Fuel Trailer", "trailerjetfuel")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::LivestockTrailer, VehicleKind::Trailer, "Livestock Trailer", "trailerlivestock")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::MotorbikeTrailer, VehicleKind::Trailer, "Motorbike Trailer", "trailermotorbike")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::QuadTrailer, VehicleKind::Trailer, "Quad Trailer", "quadtrailer").withoutPicture(),
    Entry(VehicleModel::SmallTrailer, VehicleKind::Trailer, "Small Trailer", "trailersmall")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::SmokerTrailer, VehicleKind::Trailer, "Smoker Trailer", "trailersmoker")
        .withoutPicture()
        .withoutText(),
    Entry(VehicleModel::TipTrailer, VehicleKind::Trailer, "Tip Trailer", "trailertip").withoutPicture().withoutText(),
    Entry(VehicleModel::Trailers, VehicleKind::Trailer, "Trailers", "trailers").withoutPicture(),
    Entry(VehicleModel::Voyager, VehicleKind::Trailer, "Voyager", "voyager").withoutPicture(),
    Entry(VehicleModel::WymanTrailer, VehicleKind::Trailer, "Wyman Trailer", "trailerwyman").withoutPicture(),
};

constexpr const char *kindNames[] = {
    "Super cars", "Sports cars", "Muscle and classics",
    "Coupes",     "Sedans",      "Compacts",
    "SUVs",       "Pickups",     "Off-road",
    "Vans",       "Motorcycles", "Bicycles",
    "Trucks",     "Service",     "Emergency",
    "Military",   "Boats",       "Helicopters",
    "Planes",     "Trains",      "Trailers",
};

static_assert(count(kindNames) == vehicleKinds);

} // namespace

List<const VehicleInfo> allVehicles() {
    return vehicles;
}

List<const VehicleInfo> vehiclesOf(VehicleKind kind) {
    return partOf(List<const VehicleInfo>(vehicles), kind);
}

const VehicleInfo *infoOf(VehicleModel model) {
    for (const VehicleInfo &info : vehicles) {
        if (info.model == model) {
            return &info;
        }
    }
    return nullptr;
}

const char *nameOf(const VehicleInfo &info) {
    const char *text = gameText(info.textKey);
    return text ? text : info.englishName;
}

const char *nameOf(VehicleKind kind) {
    return kindNames[static_cast<int32_t>(kind)];
}

} // namespace ol
