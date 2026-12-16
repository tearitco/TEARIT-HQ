/* nb_worker_install_global_stubs.c - standard element/event constructor global stubs (mechanical extract, single-TU include) */
    /* standard element/event constructor globals: bundles load-time-read
     * X.prototype (Object.create / extends) and branch on instanceof for a
     * long list of names. All inert; prototypes chain onto the hierarchy. */
    {
        install_DOMException(ctx, g);
        static const char *html_els[] = {
            "HTMLTemplateElement", "HTMLUnknownElement", "HTMLScriptElement",
            "HTMLStyleElement", "HTMLDivElement", "HTMLSpanElement",
            "HTMLAnchorElement", "HTMLImageElement", "HTMLInputElement",
            "HTMLButtonElement", "HTMLFormElement", "HTMLLinkElement",
            "HTMLMetaElement", "HTMLHeadElement", "HTMLBodyElement",
            "HTMLHtmlElement", "HTMLCanvasElement", "HTMLVideoElement",
            "HTMLAudioElement", "HTMLMediaElement", "HTMLIFrameElement",
            "HTMLSelectElement", "HTMLOptionElement", "HTMLTextAreaElement",
            "HTMLLabelElement", "HTMLUListElement", "HTMLLIElement",
            "HTMLTableElement", "HTMLParagraphElement", "HTMLHeadingElement",
            "HTMLTitleElement", "HTMLSlotElement", "HTMLPictureElement",
            "HTMLSourceElement", "HTMLTrackElement", "HTMLBRElement",
            "HTMLHRElement", "HTMLPreElement", "HTMLOListElement",
            "HTMLDListElement", "HTMLMenuElement", "HTMLDialogElement",
            "HTMLAreaElement", "HTMLBaseElement", "HTMLTableCaptionElement",
            "HTMLTableColElement", "HTMLTableCellElement", "HTMLTableRowElement",
            "HTMLTableSectionElement", "HTMLDataElement", "HTMLDataListElement",
            "HTMLModElement", "HTMLDirectoryElement", "HTMLEmbedElement",
            "HTMLFieldSetElement", "HTMLFontElement", "HTMLFrameElement",
            "HTMLFrameSetElement", "HTMLLegendElement", "HTMLMapElement",
            "HTMLMeterElement", "HTMLObjectElement", "HTMLOptGroupElement",
            "HTMLOutputElement", "HTMLParamElement", "HTMLProgressElement",
            "HTMLQuoteElement", "HTMLTimeElement"
        };
        for (size_t i = 0; i < sizeof(html_els) / sizeof(html_els[0]); i++)
            add_global_class(ctx, g, html_els[i], Hp);
        static const char *svg_els[] = {
            "SVGSVGElement", "SVGGraphicsElement", "SVGGeometryElement",
            "SVGPathElement", "SVGUseElement", "SVGImageElement",
            "SVGTextElement", "SVGGElement", "SVGRectElement",
            "SVGCircleElement", "SVGDefsElement", "SVGSymbolElement"
        };
        for (size_t i = 0; i < sizeof(svg_els) / sizeof(svg_els[0]); i++)
            add_global_class(ctx, g, svg_els[i], Ep);
        static const char *cdata_els[] = {
            "Comment", "ProcessingInstruction", "CDATASection"
        };
        for (size_t i = 0; i < sizeof(cdata_els) / sizeof(cdata_els[0]); i++)
            add_global_class(ctx, g, cdata_els[i], CDp);
        static const char *node_els[] = {
            "DocumentFragment", "ShadowRoot", "DocumentType", "Attr"
        };
        for (size_t i = 0; i < sizeof(node_els) / sizeof(node_els[0]); i++)
            add_global_class(ctx, g, node_els[i], Np);
        {   /* spec hierarchy: ShadowRoot extends DocumentFragment */
            JSValue sr2 = JS_GetPropertyStr(ctx, g, "ShadowRoot");
            JSValue srp2 = JS_IsObject(sr2) ? JS_GetPropertyStr(ctx, sr2, "prototype") : JS_UNDEFINED;
            JSValue df2 = JS_GetPropertyStr(ctx, g, "DocumentFragment");
            JSValue dfp2 = JS_IsObject(df2) ? JS_GetPropertyStr(ctx, df2, "prototype") : JS_UNDEFINED;
            if (JS_IsObject(srp2) && JS_IsObject(dfp2)) JS_SetPrototype(ctx, srp2, dfp2);
            JS_FreeValue(ctx, srp2); JS_FreeValue(ctx, sr2);
            JS_FreeValue(ctx, dfp2); JS_FreeValue(ctx, df2);
        }
        static const char *plain[] = {
            "NodeList", "HTMLCollection", "DOMTokenList", "NamedNodeMap",
            "MutationObserver", "MutationRecord", "CustomElementRegistry",
            "DOMParser", "XMLSerializer", "Range", "Selection",
            "Event", "CustomEvent", "MouseEvent", "KeyboardEvent",
            "PointerEvent", "TouchEvent", "FocusEvent", "InputEvent",
            "WheelEvent", "UIEvent", "ProgressEvent", "ErrorEvent",
            "MessageEvent", "DragEvent", "AnimationEvent", "TransitionEvent",
            "File", "URLSearchParams",
            "IntersectionObserver", "ResizeObserver", "PerformanceObserver"
        };
        for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); i++)
            add_global_class(ctx, g, plain[i], JS_UNDEFINED);
