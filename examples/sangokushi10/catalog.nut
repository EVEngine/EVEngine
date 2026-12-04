// Derived SQLite catalogue and queries. World state remains authoritative.
local ensureDbSchema = function(conn) {
    conn.execute(@"CREATE TABLE IF NOT EXISTS officers (
        id TEXT PRIMARY KEY,
        name TEXT NOT NULL,
        nation_id TEXT,
        city_id TEXT,
        leadership INTEGER,
        war INTEGER,
        intellect INTEGER,
        politics INTEGER,
        charm INTEGER,
        loyalty INTEGER,
        age INTEGER
    )");
    conn.execute(@"CREATE TABLE IF NOT EXISTS cities (
        id TEXT PRIMARY KEY,
        name TEXT NOT NULL,
        nation_id TEXT,
        region_id TEXT,
        agriculture INTEGER,
        commerce INTEGER,
        defense INTEGER,
        gold INTEGER,
        food INTEGER
    )");
    conn.execute(@"CREATE TABLE IF NOT EXISTS relationships (
        from_id TEXT NOT NULL,
        to_id TEXT NOT NULL,
        kind TEXT NOT NULL,
        affinity REAL NOT NULL,
        PRIMARY KEY(from_id, to_id, kind)
    )");
    conn.execute("CREATE INDEX IF NOT EXISTS idx_officer_nation_lead ON officers(nation_id, leadership DESC)");
    conn.execute("CREATE INDEX IF NOT EXISTS idx_officer_city ON officers(city_id)");
}

export function openCatalogDb() {
    local database = eve.Database();
    local conn = database.connectSQLite(":memory:");
    ensureDbSchema(conn);
    return conn;
}

local encodeCatalogValue = function(value) {
    local encoded = eve.json.encode(value);
    if (!encoded.ok) throw encoded.status.summary;
    return encoded.value;
}

local syncOfficerRow = function(conn, officer, nationId, cityId) {
    conn.upsertJson("officers", encodeCatalogValue({
        id=officer.id, name=officer.name, nation_id=nationId, city_id=cityId,
        leadership=officer.leadership, war=officer.war, intellect=officer.intellect,
        politics=officer.politics, charm=officer.charm,
        loyalty=officer.loyalty.tointeger(), age=officer.age
    }));
}

local syncCityRow = function(conn, city, nationId) {
    conn.upsertJson("cities", encodeCatalogValue({
        id=city.id, name=city.name, nation_id=nationId, region_id=city.regionId,
        agriculture=city.agriculture.tointeger(), commerce=city.commerce.tointeger(),
        defense=city.defense.tointeger(), gold=city.gold.tointeger(), food=city.food.tointeger()
    }));
}

local syncRelationRow = function(conn, fromId, toId, kind, affinity) {
    conn.upsertJson("relationships", encodeCatalogValue({
        from_id=fromId, to_id=toId, kind=kind, affinity=affinity
    }));
}

export function refreshCatalog(w) {
    local begun = w.db.beginTransaction();
    if (!begun.ok) throw begun.status.summary;
    try {
        w.db.execute("DELETE FROM officers");
        w.db.execute("DELETE FROM cities");
        w.db.execute("DELETE FROM relationships");
        foreach (city in w.cities) {
            syncCityRow(w.db, city, w.social.ownerOf(city.id));
            foreach (oid in city.officers) {
                local officer = w.officers[oid];
                syncOfficerRow(w.db, officer, w.social.ownerOf(oid), city.id);
            }
        }
        foreach (edge in w.relationEdges) {
            syncRelationRow(w.db, edge.fromId, edge.toId, edge.kind, edge.affinity);
        }
        local committed = w.db.commitTransaction();
        if (!committed.ok) throw committed.status.summary;
    } catch (err) {
        local rolledBack = w.db.rollbackTransaction();
        if (!rolledBack.ok) throw "catalogue rollback failed: " + rolledBack.status.summary;
        w.message = "目录同步失败：" + err;
    }
}

export function topOfficersJson(w, nationId, limitCount) {
    local q = w.db.from("officers");
    q.selectJson(@"[""name"",""leadership"",""war"",""city_id""]");
    q.where("nation_id", "=", encodeCatalogValue(nationId));
    q.orderBy("leadership", false);
    q.limit(limitCount);
    return q.allJson();
}

export function cityRosterJson(w, cityId) {
    local q = w.db.from("officers");
    q.selectAs("officers.name", "officer_name");
    q.selectAs("cities.name", "city_name");
    q.select("officers.leadership");
    q.select("officers.politics");
    q.innerJoin("cities", "officers.city_id", "cities.id");
    q.where("officers.city_id", "=", encodeCatalogValue(cityId));
    q.orderBy("officers.leadership", false);
    return q.allJson();
}

export function nationTreasuryJson(w) {
    local q = w.db.from("cities");
    q.select("nation_id");
    q.selectExpr("SUM(gold)", "treasury");
    q.selectExpr("SUM(food)", "granary");
    q.selectExpr("COUNT(*)", "city_count");
    q.groupBy("nation_id");
    q.having("COUNT(*)", ">=", "1");
    q.orderBy("nation_id", true);
    return q.allJson();
}

export function eliteCandidatesJson(w, nationId) {
    // nation_id = X AND loyalty <= 95 AND (war >= 90 OR intellect >= 95)
    local q = w.db.from("officers");
    q.selectJson(@"[""name"",""war"",""intellect"",""loyalty""]");
    q.where("nation_id", "=", encodeCatalogValue(nationId));
    q.where("loyalty", "<=", "95");
    q.whereAny(@"[
        {""column"":""war"",""op"":"">="",""value"":90},
        {""column"":""intellect"",""op"":"">="",""value"":95}
    ]");
    // Include advisors like Guo Jia (lead 62) while still dropping pure rookies.
    q.whereBetween("leadership", "60", "100");
    q.orderBy("war", false);
    return q.allJson();
}

export function friendshipPairsJson(w) {
    local q = w.db.from("relationships");
    q.selectAs("relationships.from_id", "from_id");
    q.selectAs("relationships.to_id", "to_id");
    q.select("relationships.affinity");
    q.selectAs("officers.name", "from_name");
    q.innerJoin("officers", "relationships.from_id", "officers.id");
    q.where("relationships.kind", "=", "\"friendship\"");
    q.where("relationships.affinity", ">=", "0.85");
    q.orderBy("relationships.affinity", false);
    q.limit(5);
    return q.allJson();
}
