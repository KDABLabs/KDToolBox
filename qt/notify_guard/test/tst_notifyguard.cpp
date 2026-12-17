/*
  This file is part of KDToolBox.

  SPDX-FileCopyrightText: 2020 Klarälvdalens Datakonsult AB, a KDAB Group company <info@kdab.com>
  Author: André Somers <andre.somers@kdab.com>

  SPDX-License-Identifier: MIT
*/
#include <QSignalSpy>
#include <QTest>

#include "notifyguard.h"

class TestClass;
using namespace KDToolBox;

class NotifyGuardTest : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

private Q_SLOTS:
    void test_noChange();
    void test_noArgument();
    void test_singleArgument();
    void test_PMFSyntax();
    void test_recursiveScope();
    void test_recursiveScope2();
    void test_recursiveScopePMF();
    void test_singleScope();
    void test_singleInsideRecursiveScope();
    void test_setResetInRecursiveScope();
    void test_invalidGuards();
    void test_moveFrom();
    void test_sharedSignalArgument();
    void test_sharedSignalRecursiveScopes();
    void test_invalidSignalArguments();
    void test_nonComparableSignalArgument();
    void test_variantSignalArgument();
};

struct CustomType
{
    int iValue;
    friend bool operator==(CustomType lhs, CustomType rhs) noexcept { return lhs.iValue == rhs.iValue; }
    friend bool operator!=(CustomType lhs, CustomType rhs) noexcept { return lhs.iValue != rhs.iValue; }
};
Q_DECLARE_METATYPE(CustomType);

struct NonComparableType
{
    int iValue;
};
Q_DECLARE_METATYPE(NonComparableType);

class TestClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString stringProperty MEMBER m_stringProperty NOTIFY stringPropertyChanged)
    Q_PROPERTY(int intProperty READ intProperty NOTIFY intPropertyChanged)
    Q_PROPERTY(int intProperty1 MEMBER m_intProperty2 NOTIFY intPropertyChanged)
    Q_PROPERTY(CustomType customProperty MEMBER m_customProperty NOTIFY customPropertyChanged)
    Q_PROPERTY(NonComparableType nonComparableProperty READ nonComparableProperty WRITE setNonComparableProperty NOTIFY
                   nonComparablePropertyChanged)

public:
    using QObject::QObject;
    int intProperty() const { return m_intProperty; }

    NonComparableType nonComparableProperty() const { return m_nonComparable; }

    void setNonComparableProperty(const NonComparableType &value)
    {
        if (value.iValue != m_nonComparable.iValue)
        {
            m_nonComparable = value;
            Q_EMIT nonComparablePropertyChanged();
        }
    }

Q_SIGNALS:
    void stringPropertyChanged(QString);
    void intPropertyChanged();
    void customPropertyChanged();
    void nonComparablePropertyChanged();
    void nonPropertySignal();

public:
    QString m_stringProperty;
    int m_intProperty = 0;
    int m_intProperty2 = 0;
    CustomType m_customProperty{0};
    NonComparableType m_nonComparable{0};
};

class SharedSignalClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool shortened READ shortened NOTIFY changed)
    Q_PROPERTY(QString text MEMBER m_text NOTIFY changed)

public:
    bool shortened() const { return m_shortened; }
    bool m_shortened = false;
    QString m_text = QStringLiteral("full text");

Q_SIGNALS:
    void changed(const QString &text);
};

class InvalidSignalClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool flag READ flag NOTIFY missingMatch)
    Q_PROPERTY(QString first MEMBER m_first NOTIFY duplicateMatch)
    Q_PROPERTY(QString second MEMBER m_second NOTIFY duplicateMatch)

public:
    bool flag() const { return m_flag; }
    bool m_flag = false;
    QString m_first;
    QString m_second;

Q_SIGNALS:
    void missingMatch(int value);
    void duplicateMatch(const QString &value);
    void tooManyArguments(int first, int second);
};

class NonComparableSignalClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(NonComparableType value READ value NOTIFY changed)
    Q_PROPERTY(bool flag READ flag NOTIFY changed)

public:
    NonComparableType value() const { return m_value; }
    bool flag() const { return m_flag; }
    NonComparableType m_value{42};
    bool m_flag = false;

Q_SIGNALS:
    void changed(NonComparableType value);
};

class DuplicateNonComparableSignalClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(NonComparableType first READ first NOTIFY changed)
    Q_PROPERTY(NonComparableType second READ second NOTIFY changed)
    Q_PROPERTY(bool flag READ flag NOTIFY changed)

public:
    NonComparableType first() const { return {1}; }
    NonComparableType second() const { return {2}; }
    bool flag() const { return false; }

Q_SIGNALS:
    void changed(NonComparableType value);
};

class VariantSignalClass : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant value MEMBER m_value NOTIFY changed)
    Q_PROPERTY(bool flag READ flag NOTIFY changed)

public:
    bool flag() const { return m_flag; }
    QVariant m_value = QStringLiteral("variant value");
    bool m_flag = false;

Q_SIGNALS:
    void changed(const QVariant &value);
};

void NotifyGuardTest::test_sharedSignalArgument()
{
    SharedSignalClass test;
    QSignalSpy spy(&test, &SharedSignalClass::changed);
    {
        NotifyGuard guard(&test, &SharedSignalClass::changed);
        QVERIFY(guard.isActive());
        test.m_shortened = true;
    }
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toString(), QStringLiteral("full text"));

    {
        NotifyGuard guard(&test, &SharedSignalClass::changed);
        test.m_text = QStringLiteral("new text");
        test.m_shortened = false;
    }
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toString(), QStringLiteral("new text"));

    {
        NotifyGuard guard(&test, &SharedSignalClass::changed);
        test.m_shortened = true;
        test.m_shortened = false;
    }
    QVERIFY(spy.isEmpty());
}

void NotifyGuardTest::test_sharedSignalRecursiveScopes()
{
    for (bool propertyFirst : {true, false})
    {
        SharedSignalClass test;
        QSignalSpy spy(&test, &SharedSignalClass::changed);
        {
            NotifyGuard outer = propertyFirst ? NotifyGuard(&test, "text")
                                              : NotifyGuard(&test, &SharedSignalClass::changed);
            QVERIFY(outer.isActive());
            {
                NotifyGuard inner = propertyFirst ? NotifyGuard(&test, &SharedSignalClass::changed)
                                                  : NotifyGuard(&test, "text");
                QVERIFY(inner.isActive());
                test.m_shortened = true;
            }
            QVERIFY(spy.isEmpty());
        }
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toString(), QStringLiteral("full text"));
    }
}

void NotifyGuardTest::test_invalidSignalArguments()
{
    InvalidSignalClass test;
    {
        NotifyGuard guard(&test, &InvalidSignalClass::missingMatch);
        QVERIFY(!guard.isActive());
    }
    {
        NotifyGuard guard(&test, &InvalidSignalClass::duplicateMatch);
        QVERIFY(!guard.isActive());
    }
    {
        QSignalSpy spy(&test, &InvalidSignalClass::duplicateMatch);
        {
            NotifyGuard outer(&test, "first");
            QVERIFY(outer.isActive());
            {
                NotifyGuard inner(&test, &InvalidSignalClass::duplicateMatch);
                QVERIFY(!inner.isActive());
                test.m_first = QStringLiteral("changed");
            }
            QVERIFY(spy.isEmpty());
        }
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.takeFirst().at(0).toString(), QStringLiteral("changed"));
    }
    {
        NotifyGuard guard(&test, &InvalidSignalClass::tooManyArguments);
        QVERIFY(!guard.isActive());
    }
}

void NotifyGuardTest::test_nonComparableSignalArgument()
{
    qRegisterMetaType<NonComparableType>("NonComparableType");
    NonComparableSignalClass test;
    int count = 0;
    int value = 0;
    connect(&test, &NonComparableSignalClass::changed, &test, [&](NonComparableType argument) {
        ++count;
        value = argument.iValue;
    });
    {
        NotifyGuard guard(&test, &NonComparableSignalClass::changed);
        QVERIFY(guard.isActive());
        test.m_flag = true;
    }
    QCOMPARE(count, 1);
    QCOMPARE(value, 42);

    DuplicateNonComparableSignalClass duplicate;
    NotifyGuard duplicateGuard(&duplicate, &DuplicateNonComparableSignalClass::changed);
    QVERIFY(!duplicateGuard.isActive());
}

void NotifyGuardTest::test_variantSignalArgument()
{
    VariantSignalClass test;
    int count = 0;
    QVariant value;
    connect(&test, &VariantSignalClass::changed, &test, [&](const QVariant &argument) {
        ++count;
        value = argument;
    });
    {
        NotifyGuard guard(&test, &VariantSignalClass::changed);
        QVERIFY(guard.isActive());
        test.m_flag = true;
    }
    QCOMPARE(count, 1);
    QCOMPARE(value, QVariant(QStringLiteral("variant value")));

    {
        NotifyGuard guard(&test, "value");
        QVERIFY(guard.isActive());
        test.m_value = QVariant{};
    }
    QCOMPARE(count, 2);
    QVERIFY(!value.isValid());
}

void NotifyGuardTest::test_noChange()
{
    TestClass test;
    QSignalSpy stringSpy(&test, &TestClass::stringPropertyChanged);
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard stringGuard(&test, "stringProperty");
        NotifyGuard intGuard(&test, "intProperty");
        QVERIFY(stringGuard.isActive());
        QVERIFY(intGuard.isActive());
    }

    QVERIFY(stringSpy.isEmpty());
    QVERIFY(intSpy.isEmpty());
}

void NotifyGuardTest::test_noArgument()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard intGuard(&test, "intProperty");
        QVERIFY(intGuard.isActive());
        test.m_intProperty = 42;
    }

    QCOMPARE(intSpy.count(), 1);
}

void NotifyGuardTest::test_singleArgument()
{
    TestClass test;
    QSignalSpy stringSpy(&test, &TestClass::stringPropertyChanged);
    const QString testString = QStringLiteral("Some test string");
    {
        NotifyGuard stringGuard(&test, "stringProperty");
        QVERIFY(stringGuard.isActive());
        test.m_stringProperty = testString;
    }

    QCOMPARE(stringSpy.count(), 1);
    QCOMPARE(stringSpy.at(0).at(0).toString(), testString);
}

void NotifyGuardTest::test_PMFSyntax()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);

    // change int 1
    {
        NotifyGuard guard(&test, &TestClass::intPropertyChanged);
        QVERIFY(guard.isActive());
        test.m_intProperty++;
    }
    QCOMPARE(intSpy.count(), 1);
    intSpy.clear();

    // change int 2
    {
        NotifyGuard guard(&test, &TestClass::intPropertyChanged);
        QVERIFY(guard.isActive());
        test.m_intProperty2++;
    }
    QCOMPARE(intSpy.count(), 1);
    intSpy.clear();

    // change both ints
    {
        NotifyGuard guard(&test, &TestClass::intPropertyChanged);
        QVERIFY(guard.isActive());
        test.m_intProperty++;
        test.m_intProperty2++;
    }
    QCOMPARE(intSpy.count(), 1);
    intSpy.clear();

    // no change
    {
        NotifyGuard guard(&test, &TestClass::intPropertyChanged);
        QVERIFY(guard.isActive());
    }
    QCOMPARE(intSpy.count(), 0);
    intSpy.clear();
}

void NotifyGuardTest::test_recursiveScope()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, "intProperty", NotifyGuard::RecursiveScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty2 = 11;
            // innerGuard should _not_ emit, as intProperty2 uses the same notification signal as intProperty which is
            // already in a scope
        }
        QVERIFY(intSpy.isEmpty());
        test.m_intProperty = 42;
    }

    QCOMPARE(intSpy.count(), 1);
}

void NotifyGuardTest::test_recursiveScope2()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, "intProperty", NotifyGuard::RecursiveScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty2 = 11;
            // innerGuard should _not_ emit, as intProperty2 uses the same notification signal as intProperty which is
            // already in a scope
        }
        QVERIFY(intSpy.isEmpty());
    }

    // only on the outer guard should the signal emit, even though the guard on the changed property is the innerGuard
    QCOMPARE(intSpy.count(), 1);
}

void NotifyGuardTest::test_recursiveScopePMF()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty2 = 11;
            test.m_intProperty = 12;
            // innerGuard should _not_ emit, as intProperty2 uses the same notification signal as intProperty which is
            // already in a scope
        }
        QVERIFY(intSpy.isEmpty());
        test.m_intProperty = 42;
    }

    // only on the outer guard should the signal emit, even though the guard on the changed property is the innerGuard
    QCOMPARE(intSpy.count(), 1);

    // test second iteration. Uncovered a bug that caused the implementation to work the first time, but not a second
    // time, so testing for that.
    test.m_intProperty = 0;
    test.m_intProperty2 = 0;
    intSpy.clear();

    {
        NotifyGuard outerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, &TestClass::intPropertyChanged, NotifyGuard::RecursiveScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty2 = 11;
            test.m_intProperty = 12;
            // innerGuard should _not_ emit, as intProperty2 uses the same notification signal as intProperty which is
            // already in a scope
        }
        QVERIFY(intSpy.isEmpty());
        test.m_intProperty = 42;
    }

    // only on the outer guard should the signal emit, even though the guard on the changed property is the innerGuard
    QCOMPARE(intSpy.count(), 1);
}

void NotifyGuardTest::test_singleScope()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, "intProperty", NotifyGuard::SingleScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, "intProperty", NotifyGuard::SingleScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty = 11;
            // innerGuards _should_ emit
        }
        QCOMPARE(intSpy.count(), 1);
        test.m_intProperty = 42;
    }

    QCOMPARE(intSpy.count(), 2);
}

void NotifyGuardTest::test_singleInsideRecursiveScope()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, "intProperty", NotifyGuard::RecursiveScope);
        QVERIFY(outerGuard.isActive());
        {
            NotifyGuard innerGuard(&test, "intProperty", NotifyGuard::SingleScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty = 11;
            // innerGuards _should_ emit
        }
        QCOMPARE(intSpy.count(), 1);
        test.m_intProperty = 42;
    }

    QCOMPARE(intSpy.count(), 2);
}

void NotifyGuardTest::test_setResetInRecursiveScope()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    {
        NotifyGuard outerGuard(&test, "intProperty", NotifyGuard::RecursiveScope);
        {
            NotifyGuard innerGuard(&test, "intProperty1", NotifyGuard::RecursiveScope);
            QVERIFY(innerGuard.isActive());
            test.m_intProperty = 11;
        }
        QVERIFY(outerGuard.isActive());

        QVERIFY(intSpy.isEmpty());

        {
            NotifyGuard innerGuard(&test, "intProperty1", NotifyGuard::RecursiveScope);
            test.m_intProperty = 0;
        }
        QVERIFY(intSpy.isEmpty());

        test.m_intProperty = 42;
    }

    // This is a bit of a weird one actually. Would we expect signals to be emitted here or not? How many?
    QCOMPARE(intSpy.count(), 1);
}

void NotifyGuardTest::test_invalidGuards()
{
    TestClass test;

    {
        NotifyGuard guard;
        QVERIFY(!guard.isActive());
    }

    qDebug() << "Note: we expect some warning messages below; we're testing expected fail cases.";
    {
        NotifyGuard guard(&test, "invalidProperty");
        QVERIFY(!guard.isActive());
    }

    {
        NotifyGuard guard(&test, &TestClass::nonPropertySignal);
        QVERIFY(!guard.isActive());
    }

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // try with unregistered custom type. There is no need for explicit registration with Qt 6, so guard construction
    // would fail-to-fail.
    {
        NotifyGuard guard(&test, "customProperty");
        QVERIFY(!guard.isActive());
    }

    {
        NotifyGuard guard(&test, &TestClass::customPropertyChanged);
        QVERIFY(!guard.isActive());
    }

    // now, register the comparator, and try again
    QMetaType::registerEqualsComparator<CustomType>();
#else
    // try with non-comparable type. This one should not be auto-registered with Qt 6
    {
        NotifyGuard guard(&test, "nonComparableProperty");
        QVERIFY(!guard.isActive());
    }

    {
        NotifyGuard guard(&test, &TestClass::nonComparablePropertyChanged);
        QVERIFY(!guard.isActive());
    }
#endif
    qDebug() << "End of expected warning messages.";

    {
        NotifyGuard guard(&test, "customProperty");
        QVERIFY(guard.isActive());
    }

    {
        NotifyGuard guard(&test, &TestClass::customPropertyChanged);
        QVERIFY(guard.isActive());
    }
}

void NotifyGuardTest::test_moveFrom()
{
    TestClass test;
    QSignalSpy intSpy(&test, &TestClass::intPropertyChanged);
    QSignalSpy stringSpy(&test, &TestClass::stringPropertyChanged);
    {
        NotifyGuard guard;
        QVERIFY(!guard.isActive());
        if (intSpy.isEmpty())
        {
            guard = NotifyGuard(&test, "intProperty");
        }
        else
        {
            guard = NotifyGuard(&test, "stringProperty");
        }
        QVERIFY(guard.isActive());

        test.m_intProperty = 42;
    }

    QCOMPARE(intSpy.count(), 1);
    QCOMPARE(stringSpy.count(), 0);
}

QTEST_MAIN(NotifyGuardTest)

#include "tst_notifyguard.moc"
