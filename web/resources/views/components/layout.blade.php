@props(['title', 'narrow' => false])
<!doctype html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta name="color-scheme" content="dark">
    <meta name="theme-color" content="#16110f">
    <title>{{ $title }} | {{ config('app.name') }}</title>
    <link rel="preload" href="/fonts/GrenzeGotisch-SemiBold.woff2" as="font" type="font/woff2" crossorigin>
    <link rel="stylesheet" href="/css/drawn.css">
    <link rel="stylesheet" href="/css/site.css">
</head>
<body>
    <header>
        <a class="logo" href="/"><img src="/images/logo.svg" width="1038" height="162" alt="{{ config('app.name') }}"></a>
        <nav>
            <ul>
                @if (config('nanommo.play_url'))
                    <li style="--icon: var(--icon-sword)"><a href="{{ config('nanommo.play_url') }}">Play</a></li>
                @endif
                <x-tab href="/" icon="party">Rankings</x-tab>
                <x-tab href="/guilds" icon="guild">Guilds</x-tab>
                <x-tab href="/shop" icon="bag">Shop</x-tab>
                @can('admin')
                    <x-tab href="/reports" icon="quests">Reports</x-tab>
                @endcan
            </ul>
            <ul>
                @auth
                    <li class="who" style="--icon: var(--icon-character)">{{ auth()->user()->username }}</li>
                    <li class="plain">
                        <form method="post" action="/logout">
                            @csrf
                            <button>Log out</button>
                        </form>
                    </li>
                @else
                    <x-tab href="/login" icon="character">Log in</x-tab>
                    <li class="plain"><a href="/register" @if (request()->is('register')) aria-current="page" @endif>Create account</a></li>
                @endauth
            </ul>
        </nav>
    </header>
    <main @class(['narrow' => $narrow])>
        <div class="wood"></div>
        {{ $slot }}
    </main>
    <footer>
        <small>
            nanoMMO is an open-source MMORPG built from scratch in C++. The code is on
            <a href="https://github.com/nanoMMO/nanoMMO">GitHub</a>, and
            <a href="https://nanommo.github.io/">the docs</a> explain how it works.
        </small>
    </footer>
</body>
</html>
