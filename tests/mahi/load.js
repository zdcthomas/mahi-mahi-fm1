// The prototype's model, straight from its page: the reference that the C code must match bit for bit.
const fs = require("fs"), path = require("path"), os = require("os");
const page = process.env.MAHI_PAGE || path.join(__dirname, "../../prototype/PROTOTYPE-mahi-mahi-creatures.html");
const src = fs.readFileSync(page, "utf8").match(/<script id="model">([\s\S]*?)<\/script>/)[1];
const m = { exports: {} }; new Function("module", src)(m); module.exports = m.exports;
