# RapidXML (standalone)

Header-only XML parser by Marcin Kalicinski, **without Boost**.

This is the original RapidXML 1.13-style API (`rapidxml::xml_document`, etc.).

This header-only dependency is used by Sunder's XML schema support and does not
introduce a renderer or engine dependency. Do **not** replace it with
Boost.PropertyTree's `boost/property_tree/detail/rapidxml.hpp` (that requires
`<boost/config.hpp>` and will break Termux/Android builds).
