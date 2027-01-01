const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const header = fs.readFileSync(path.join(__dirname, '../src/nickel-qt5/kepub-reader/highlight_range.h'), 'utf8');
const script = header.match(/R"JS\(([\s\S]*?)\)JS"/)[1];

function element(nodeName, ...childNodes) {
    const node = {nodeType: 1, nodeName, childNodes, lastChild: childNodes.at(-1)};
    childNodes.forEach((child, i) => Object.assign(child, {parentNode: node, previousSibling: childNodes[i - 1]}));
    return node;
}

function fixture() {
    const text = data => ({nodeType: 3, data, length: data.length});
    const first = text('Title'), last = text('final sunset.'), after = text('After');
    const chapter = element('body', element('span', first),
        element('p', element('span', element('i', last), element('br'))),
        text('\n'), element('hr'), element('span', after));
    const range = {
        startContainer: last, startOffset: 1, endContainer: chapter, endOffset: 3,
        intersectsNode: node => node !== first && node !== first.parentNode,
        setEnd(node, offset) { this.endContainer = node; this.endOffset = offset; }
    };
    const context = vm.createContext({
        getKoboTagAncestorForTextNode: node => [first, last, after].includes(node),
        highlightRange(...args) { return args; }
    });
    vm.runInContext(script, context);
    return {context, range, last, after};
}

test('a divider gap ends at the last selected text and preserves annotation arguments', () => {
    const {context, range, last} = fixture();
    const installed = context.highlightRange;
    vm.runInContext(script, context);
    assert.equal(context.highlightRange, installed);
    const args = [range, true, true, 'note', 'existing-id'];
    assert.deepEqual(installed(...args), args);
    assert.equal(range.endContainer, last);
    assert.equal(range.endOffset, last.length);
});

test('a selection extending over the divider uses the later text', () => {
    const {context, range, after} = fixture();
    range.endOffset = 5;
    context.highlightRange(range, true);
    assert.equal(range.endContainer, after);
    assert.equal(range.endOffset, after.length);
});

test('painting, ordinary endpoints and unsupported selections pass through', () => {
    const {context, range, last} = fixture();
    for (const [save, change] of [
        [false, {}], [true, {endContainer: last, endOffset: 3}],
        [true, {collapsed: true}], [true, {startContainer: {}}],
        [true, {endOffset: 0}], [true, {intersectsNode: undefined}],
        [true, {intersectsNode: () => false}], [true, {startOffset: last.length}],
        [true, {endContainer: element('p', element('img')), endOffset: 1}]
    ]) {
        const r = {...range, ...change};
        const before = {...r};
        assert.deepEqual(context.highlightRange(r, save), [r, save]);
        assert.deepEqual(r, before);
    }
});
