#include "teleport/teleport.hpp"

#include "teleport/building_visit.hpp"
#include "teleport/locations.hpp"
#include "teleport/place_names.hpp"

using namespace ol;

namespace {

const char *buildingGameName(const CatalogEntry &entry) {
    return placeGameText(entry.name);
}

/* The names here are the same in every language. */

/* Where the middle of each building is. The place to stand in it is searched for on arrival. */

constexpr CatalogEntry secretBases[] = {
    place("Abandoned site underground", -2658.2F, -4197.8F, -8.9F),
    place("Abandoned site entrance", -2646.0F, -4163.8F, 1.5F),
    place("IAA black site", -5673.2F, -1638.2F, 4.2F),
    place("IAA black site laboratory 1", -5733.8F, -1553.0F, -18.4F),
    place("IAA black site laboratory 2", -5711.3F, -1527.0F, -18.4F),
    place("Presidential bunker", 144.4F, 5278.9F, 0.0F),
    place("Forgotten bunker 1", -2546.3F, 5449.3F, 33.4F),
    place("Forgotten bunker 2", -1763.6F, 8536.2F, -2.6F),
    place("Research facility laboratory", -3972.6F, -4096.3F, 1.6F),
    place("Underwater laboratory 1", -8773.2F, -6754.1F, -44.0F),
    place("Underwater laboratory 2", -7625.4F, -4805.3F, -25.2F),
    place("Underwater laboratory 3", -9680.5F, 3352.9F, -30.2F),
    place("Underwater laboratory 4", -1445.2F, -6873.4F, -38.5F),
    place("Underwater laboratory 5", 839.4F, 5490.3F, -29.0F),
};

constexpr CatalogEntry policeAndPrison[] = {
    place("Vice-Dale police department", -805.5F, 800.9F, 11.1F),
    place("Hamlet police station", -2654.5F, -3530.5F, 9.4F),
    place("Hamlet jail", -2775.2F, -2915.8F, 11.3F),
    place("State prison 1", -4971.0F, 1741.3F, 25.9F),
    place("State prison 2", -5020.5F, 1739.1F, 29.0F),
    place("State prison 3", -5134.9F, 1641.9F, 24.3F),
    place("Prison guard tower", -5185.3F, 1768.2F, 25.3F),
    place("Coast guard hangar", -7552.9F, 1961.6F, 1.7F),
    place("Coast guard recovery center", -7539.7F, 2018.9F, 1.7F),
    place("Coast guard warehouse", 1087.1F, -24.6F, 4.0F),
    place("Fire station 9", -788.3F, 1743.1F, 4.8F),
    place("Fire station 35", 559.0F, -566.9F, 4.5F),
};

constexpr CatalogEntry publicPlaces[] = {
    place("Vice City Hospital 1", -1085.8F, 940.9F, 5.4F),
    place("Vice City Hospital 2", -1052.6F, 898.9F, 4.9F),
    place("Vice City Hospital 3", -1045.1F, 959.5F, 2.4F),
    place("St. Vitus Medical", 1027.4F, 2101.3F, 2.0F),
    place("St. Vitus Treatment", 1188.5F, 2191.2F, 1.6F),
    place("Galina Opera House", -512.9F, 698.6F, 2.0F),
    place("Lawton Theater & gym", 1428.3F, 1746.7F, 6.2F),
    place("Vice City Oceanarium", 75.9F, -1619.3F, 6.4F),
    place("Grassrivers visitor center", -2690.1F, -4802.3F, 1.7F),
    place("Cellerica Center", -1300.0F, 2689.9F, 9.8F),
};

constexpr CatalogEntry travel[] = {
    place("Airport arrivals", -2327.0F, -772.0F, 2.0F),
    place("Airport security & shops", -2363.4F, -772.0F, 9.9F),
    place("Airport gates", -2465.8F, -772.0F, 8.0F),
    place("Airport basement", -2359.3F, -771.9F, -2.7F),
    place("Private jet terminal", -2696.1F, -78.5F, 3.4F),
    place("Cruise terminal", 349.7F, -355.0F, 3.8F),
    place("Cruise ship 1", 404.6F, -308.6F, 9.3F),
    place("Cruise ship 2", 251.1F, -265.4F, 9.5F),
    place("Cruise ship 3", 413.7F, -309.0F, 38.2F),
    place("Cruise ship 4", 253.0F, -265.9F, 36.7F),
    place("Civic Center station 1", -1534.8F, -205.3F, 18.7F),
    place("Civic Center station 2", -1570.4F, -274.2F, 18.7F),
    place("Key Lento airfield hangar", -7193.0F, -6932.4F, 2.9F),
    place("Edwards airport hangar", -5935.3F, -2395.4F, 1.5F),
};

constexpr CatalogEntry offices[] = {
    place("Sinfrontera bank hall", -965.4F, -1240.4F, 4.6F),
    place("Sinfrontera bank vault", -967.3F, -1239.4F, -0.1F),
    place("ShoreFront head office", -404.0F, -493.1F, 2.9F),
    place("Lombank head office", -1111.8F, -1460.3F, 3.0F),
    place("Druthers State Bank", -1393.2F, 2793.0F, 9.8F),
    place("Harrelson Building", -887.2F, 316.0F, 2.0F),
    place("Limit Tower", -886.2F, -133.9F, 2.0F),
    place("Kensinger Tower", -743.9F, 303.2F, 6.4F),
    place("CBA Independent", -852.5F, -101.8F, 2.5F),
    place("Megamundo lobby", -472.5F, -294.3F, 2.9F),
    place("Megamundo top floor", -471.9F, -293.7F, 88.4F),
    place("New Quay Plaza", -471.6F, -151.6F, 1.5F),
    place("Lucretia Law Group", -546.2F, 203.1F, 1.4F),
    place("H. S. Legal Services", -1491.1F, 887.8F, 2.7F),
    place("Newspaper printing works", -1021.0F, 2938.1F, 11.0F),
    place("Recycling plant", -2368.0F, 2674.1F, 23.2F),
};

constexpr CatalogEntry clubs[] = {
    place("Jack of Hearts", -688.6F, 1209.7F, 2.6F),
    place("VYB", 2009.8F, 1167.9F, 1.0F),
    place("The Vault", -772.1F, 473.8F, 3.4F),
    place("NINE1NINE", -680.1F, 491.5F, 2.6F),
    place("Acai Dreams upstairs", 1976.6F, -324.8F, 131.0F),
    place("The Rusty Anchor", -2255.1F, -5267.8F, 2.9F),
    place("The Thirsty Wolf", -2025.0F, 3905.7F, 25.0F),
    place("Jacob's Tavern", -1105.4F, 6488.0F, 29.6F),
};

constexpr CatalogEntry fun[] = {
    place("Kingpin Bowling", -6387.1F, 3219.7F, 4.0F),
    place("Raceway control room", -2978.3F, 4646.5F, 30.0F),
    place("Sound4Sound recording studio", -397.6F, 1915.4F, 2.4F),
    place("Pronto Art", -332.8F, 1669.8F, 2.1F),
    place("Ocean Beach mall", 1612.1F, 266.1F, 1.9F),
    place("Downtown mall", -876.0F, 95.4F, 2.0F),
    place("Waning Sands mall", -192.5F, 3995.4F, 5.6F),
    place("Status Auto Imports", -559.7F, 1466.3F, 2.0F),
    place("Übermacht Dealers", -1617.1F, -1884.6F, 4.2F),
    place("Dynamix Fitness", -357.8F, 1508.4F, 2.1F),
    place("Venus Fitness", 1606.1F, 376.5F, 3.7F),
    place("Zenith gym", -825.5F, -558.0F, 1.9F),
    place("Psychic fortune teller", -2953.9F, -6517.7F, 3.4F),
};

constexpr CatalogEntry homes[] = {
    place("Cecilia's Mansion", -1421.9F, 3365.2F, 32.7F),
    place("Island mansion", 576.1F, 378.0F, 3.7F),
    place("Elm Row Treatment", -364.6F, -2642.4F, 2.3F),
    place("Villa by the water", 487.5F, 1211.6F, 5.9F),
    place("Evergreen Cabin", -1875.5F, 7021.0F, 53.2F),
    place("Stilt house", 77.2F, -3040.8F, 4.8F),
    place("Y Hotel lobby", 1968.2F, 1580.6F, 3.5F),
    place("Y Hotel rooms", 1969.5F, 1584.5F, 24.7F),
    place("Hotel suite", 1979.4F, 1820.6F, 15.5F),
    place("Grand Majestic", -1068.2F, -1307.2F, 2.7F),
    place("Aichi", 1488.7F, 2635.0F, 2.0F),
    place("Capri Country Club", -7232.5F, 162.5F, 5.8F),
};

constexpr CatalogEntry caves[] = {
    place("Flooded cave 1 (you dive)", -4524.7F, 2700.4F, 2.1F),
    place("Flooded cave 2 (you dive)", -4463.9F, 2792.3F, -1.8F),
    place("Flooded cave 3 (you dive)", -4476.6F, 2763.3F, 3.9F),
    place("MacAlister Gold Mine", -3346.1F, 7634.9F, 57.7F),
    place("Tunnel at Mount Kalaga", -3234.7F, 7190.7F, 56.9F),
    place("Abandoned radio station", -7490.4F, 3262.0F, 36.0F),
    place("Abandoned radar base", -4955.3F, -2554.5F, 1.9F),
    place("Cougar's Cave", -3338.2F, 860.3F, 5.9F),
    place("Carter Mining works", -3891.1F, 8592.3F, 3.2F),
};

constexpr CatalogGroup groups[] = {
    {.name = "Secret bases", .entries = secretBases},
    {.name = "Police & prison", .entries = policeAndPrison},
    {.name = "Hospital & public", .entries = publicPlaces},
    {.name = "Travel", .entries = travel},
    {.name = "Banks & offices", .entries = offices},
    {.name = "Clubs & bars", .entries = clubs},
    {.name = "Fun & shopping", .entries = fun},
    {.name = "Homes & hotels", .entries = homes},
    {.name = "Caves & ruins", .entries = caves},
};

BuildingVisit visit;
Vec3 outside; /* where the player was before going in */

void enter(const CatalogEntry &entry) {
    const Player player = Player::current();
    if (player.vehicle()) {
        showProblem("Leave your vehicle first.");
        return;
    }
    const Vec3 start = player.position();
    const bool isOutside = menu::natives::interiorAt.call<int32_t>(start) == 0;
    if (visit.start(positionOf(entry)) && (isOutside || outside.lengthSquared() == 0.0F)) {
        outside = start;
    }
}

void leave() {
    if (outside.lengthSquared() == 0.0F) {
        showProblem("You have not been taken into a building yet.");
    } else if (!visit.isRunning()) {
        Player::teleport(outside);
    }
}

/* What was outside is no good after another game was loaded. */
constexpr Events events = {
    .playEnded =
        [] {
            visit.cancel();
            outside = {};
        },
    .playerDied = [] { visit.cancel(); },
};

constexpr Item leaveItem = Action("Back outside", leave)
                               .needs(needs<BuildingVisit::needs>)
                               .about("Brings you back to where you were before you went in");

constexpr Catalog buildings = {
    .groups = groups,
    .choose = enter,
    .needs = needs<BuildingVisit::needs>,
    .above = &leaveItem,
    .areNames = true,
    .gameNameOf = buildingGameName,
};

} // namespace

const Feature buildingsFeature = {
    .init =
        [] {
            visit.reset();
            outside = {};
        },
    .frame = [] { visit.update(); },
    .events = &events,
    .stop = [] { return !visit.isRunning(); },
};

Page buildingsPage = {
    .title = "Inside buildings",
    .opened = [](const Page & /*page*/) { buildings.open(buildingsPage); },
    .keepsRows = true,
};
