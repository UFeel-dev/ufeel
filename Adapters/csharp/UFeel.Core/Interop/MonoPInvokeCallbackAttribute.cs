#nullable enable

using System;

namespace UFeel.Interop
{
    // * IL2CPP only allows native code to call static methods with an attribute of this name

    [AttributeUsage(AttributeTargets.Method)]
    internal sealed class MonoPInvokeCallbackAttribute : Attribute
    {
        public MonoPInvokeCallbackAttribute(Type type)
        {
            Type = type;
        }

        public Type Type { get; }
    }
}
