#pragma once

// Install after Nickel defines highlightRange in each chapter. Element offsets
// count children, so the first node AFTER the selection is childNodes[offset].
// Walk backwards only inside the selection, stopping at the first text or media.
static const char highlightRangeScript[] = R"JS(
(function () {
    if (typeof highlightRange !== 'function' || highlightRange.nfRange ||
        typeof getKoboTagAncestorForTextNode !== 'function') return;

    function adjust(r) {
        var parent = r.endContainer;
        if (r.collapsed || parent.nodeType !== 1 || getKoboTagAncestorForTextNode(parent) ||
            !getKoboTagAncestorForTextNode(r.startContainer)) return;

        var node = parent.childNodes[r.endOffset - 1];
        while (node && r.intersectsNode(node)) {
            while (node.lastChild) node = node.lastChild;
            if (node.nodeType === 3 && /\S/.test(node.data)) {
                if (getKoboTagAncestorForTextNode(node) &&
                    (node !== r.startContainer || r.startOffset < node.length))
                    r.setEnd(node, node.length);
                return;
            }
            if (node.nodeType === 1 && !/^(br|hr)$/i.test(node.nodeName)) return;
            while (node !== parent && !node.previousSibling) node = node.parentNode;
            if (node === parent) return;
            node = node.previousSibling;
        }
    }

    var stock = highlightRange;
    highlightRange = function (range, save) {
        if (save && range && typeof range.intersectsNode === 'function') {
            try { adjust(range); } catch (e) { /* Leave unfamiliar selections to Nickel. */ }
        }
        return stock.apply(this, arguments);
    };
    highlightRange.nfRange = true;
})();
)JS";
