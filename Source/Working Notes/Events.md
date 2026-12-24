# Events

The author's side of the footnote of the same name.

## EventParamOf

Only the primary template is exported; the partial specialization for a lambda or a functor, read
off its operator(), is not an exportable declaration and does not need to be - it is reachable from
the module wherever the primary is used.

## OnEventTag

A tag base rather than a template-id match, so that a caller can keep a thin named subclass for
compatibility and still have it recognized as a handler by the routing.

## OnEvent

One property type serves every event, so an emitter needs no named handler type per event it
raises. The event is already written in the handler, and a name for it would only say the same
thing twice.

## Handler storage

EventDispatcher::connect wraps each handler in a lambda that casts Event& to the event type
the handler accepts. Each instantiation gives that lambda a distinct type. The implementations
of std::function in MSVC and libc++ keep type information for target inspection. The names
can include the template arguments of the entire enclosing call. The dispatcher only calls,
copies, moves and destroys the wrapper, so StoredCallback provides those operations directly.

The 40-byte buffer, the call pointer, the operations pointer and the connection ID occupy 64 bytes
per listener on x64. A null operations pointer selects a byte copy for a wrapper with a trivial
copy constructor that is also trivially copyable. Other wrappers have a table of typed copy,
move and destroy functions. The call goes through its own pointer in either case.

The listener vector moves entries on growth and on disconnect. A wrapper whose move could
throw goes on the heap, as does one that exceeds the size or alignment of the buffer. Moving
the entry then transfers a unique_ptr. Copying it constructs a separate handler so two
dispatchers can update their own captures independently.
