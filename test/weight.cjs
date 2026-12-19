const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const source = fs.readFileSync(process.env.NFX6_ENGINE ||
    path.join(__dirname, '../src/nickel-qt6/reader/assets.cc'), 'utf8');
const handlers = [...source.matchAll(/fontWeight:function\(e,t\)\{if\((l|c)\)return!1;const old=Array.from\((s|a)\|\|\[\]\).*?return!0\}/g)];
const tolino = [...source.matchAll(/fontWeight:function\(e,t\)\{if\(a\)return!1;g\(.*?return!0\}/g)];
assert.equal(handlers.length + tolino.length, process.env.NFX6_ENGINE ? 1 : 3);
if (!process.env.NFX6_ENGINE) assert.equal(tolino.length, 1);

for (const [handler] of tolino) {
    test('Tolino changes only the weight class and skips fixed layout', () => {
        const changes = [];
        const context = vm.createContext({a: false, g: (...args) => changes.push(args)});
        const apply = vm.runInContext('({' + handler + '}).fontWeight', context);
        for (const weight of [0, 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000]) {
            assert.equal(apply(weight, 700), true);
            assert.deepEqual(changes.pop(), [weight >= 100 && weight <= 900 ? 'fw_' + weight : '', 'fw_700']);
        }
        context.a = true;
        assert.equal(apply(900, 400), false);
        assert.deepEqual(changes, []);
    });
}

for (const [handler, guard, classList] of handlers) {
    test(`slider retains authored faces and removes stale weight classes (${guard})`, () => {
        for (const value of [0, 100, 200, 300, 400, 500, 600, 700, 800, 900]) {
            const classes = new Set(['fw_700', 'fs_12']);
            const context = vm.createContext({[guard]: false, [classList]: classes,
                p: (added, removed) => { classes.delete(removed); if (added) classes.add(added); },
                y: () => assert.fail('changed authored weight'),
                b: () => assert.fail('removed authored weight')});
            const apply = vm.runInContext(`({${handler}}).fontWeight`, context);
            assert.equal(apply(value, 100), true);
            assert.deepEqual([...classes], value ? ['fs_12', 'fw_' + value] : ['fs_12']);
        }
    });

    test(`fixed-layout publications retain native handling (${guard})`, () => {
        const context = vm.createContext({[guard]: true,
            p: () => assert.fail('changed fixed-layout styles')});
        assert.equal(vm.runInContext(`({${handler}}).fontWeight(900,400)`, context), false);
    });
}

test('chapter stroke tracks screen pixels when the reader changes zoom', () => {
    const file = fs.readFileSync(path.join(__dirname, '../src/nickel-qt6/reader/assets.cc'), 'utf8');
    const script = file.match(/R"JS\(([\s\S]*?)\)JS"/)[1];
    const css = new Map();
    let wake, listeners = 0;
    const win = {devicePixelRatio: 34 / 15, matchMedia: () => ({
        addEventListener(event, fn, options) {
            assert.equal(event, 'change');
            assert.equal(options.once, true);
            wake = fn;
            listeners++;
        }
    })};
    const doc = {defaultView: win, documentElement: {style: {
        getPropertyValue: key => css.get(key),
        setProperty: (key, value) => css.set(key, value)
    }}};
    const apply = vm.runInNewContext(script + '\nnfx6TrackStrokeScale');
    apply(doc);
    apply(doc);
    assert.equal(listeners, 1);
    for (const zoom of [34 / 15, 3.2, 1]) {
        win.devicePixelRatio = zoom;
        wake();
        assert.ok(Math.abs(parseFloat(css.get('--nfx-stroke-pixel')) * zoom - 1) < 1e-12);
    }
});

test('6.1 refreshes the page when the applied weight changes', () => {
    const table = fs.readFileSync(path.join(__dirname, '../src/nickel-qt6/reader/assets.cc'), 'utf8');
    const prefix = table.match(/"(applyReadingSettings\(e,t\)\{const weightChanged=.*?\?)"/)[1];
    let refreshes = 0;
    const reader = {
        sectionStyles: {setReadingSettings: () => true},
        updatePageInfoDebounced: () => { refreshes++; }
    };
    const apply = vm.runInNewContext(`({${prefix}this.updatePageInfoDebounced():n}}).applyReadingSettings`);
    for (const weight of [100, 100, 300, 300, 100]) {
        apply.call(reader, {fontWeight: weight, textAlign: 'left'}, 'left');
    }
    assert.equal(refreshes, 3);
    apply.call(reader, {fontWeight: 100, textAlign: 'right'}, 'left');
    assert.equal(refreshes, 4);
});
