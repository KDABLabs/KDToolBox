# NotifyGuard

This class is a generic property notification guard, that can
monitor if a property was modified between the point of construction
and destruction of the guard object. If the property was modified,
the property's notifySignal will be emitted on destruction of
the guard object. This is useful for classes with very complex
property settings, classes with interdependent properties and classes
where a single method may set change multiple properties at the
same time.

NotifyGuard requires a notify signal with at most one argument. When
constructed from a property name, an argument must match that property's
type. When constructed from a signal, exactly one property using that signal
must match the argument type, and its current value is passed to the signal.
Other properties using that signal may have different types.

A NotifyGuard can be constructed using a property name or using
a pointer to a notify signal. In the first case, only the
indicated property will be monitored for changes. When using a
pointer to a notify signal, all properties using that notification
signal will be monitored for changes.

```cpp
NotifyGuard singlePropertyGuard(this, "thePropertyName");
NotifyGuard potentiallyMultiPropertyGuard(this, &ThisClass::theNotifySignal);
```

NotifyGuard can work either in SingleScope or in RecursiveScope
mode (the default). In SingleScope, NotifyGuard only cares about
itself and will always emit the notify signal if the value of the
property has changed on destruction of the guard object. In
RecursiveScope mode, NotifyGuard will make sure that a notification
signal is only emitted once, from the outermost scope created for
the given notify signal. This minimizes the number of signal
emissions to prevent potentially expensive updates.

```cpp
NotifyGuard singlePropertyGuard(this, "thePropertyName", NotifyGuard::SingleScope);
NotifyGuard potentiallyMultiPropertyGuard(this, &ThisClass::theNotifySignal, NotifyGuard::RecursiveScope);
```

RecursiveScope is the default mode and may be left off.
