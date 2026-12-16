<x-layout>
    <h1>Shop</h1>
    <p>
        There are no real payments here. The prices are in gold, which the world takes from the
        character you pick as it hands them the item in the game, within ten seconds while they play,
        or as they next enter the world.
    </p>
    <form method="post" action="/shop">
        @csrf
        <label>
            Character
            <select name="character" required>
                @foreach ($characters as $character)
                    <option value="{{ $character->id }}" @selected(old('character') == $character->id)>
                        {{ $character->name }} in {{ $character->world }}, with {{ $character->gold ?? 0 }} gold
                    </option>
                @endforeach
            </select>
            @error('item')
                <small>{{ $message }}</small>
            @enderror
        </label>
        <table>
            <thead>
                <tr>
                    <th>Item</th>
                    <th>Price</th>
                    <th></th>
                </tr>
            </thead>
            <tbody>
                @foreach ($items as $id => $item)
                    <tr>
                        <td>{{ $item['name'] }}</td>
                        <td>{{ $item['price'] }} gold</td>
                        <td><button name="item" value="{{ $id }}">Buy</button></td>
                    </tr>
                @endforeach
            </tbody>
        </table>
    </form>
    <h2>Deliveries</h2>
    <table>
        <thead>
            <tr>
                <th>Bought</th>
                <th>For</th>
                <th>Item</th>
                <th>Price</th>
                <th>Delivered</th>
            </tr>
        </thead>
        <tbody>
            @forelse ($deliveries as $delivery)
                <tr>
                    <td>{{ $delivery->created_at }}</td>
                    <td>{{ $delivery->name }}</td>
                    <td>{{ $items[$delivery->item]['name'] ?? $delivery->item }}</td>
                    <td>{{ $delivery->price }} gold</td>
                    <td>{{ $delivery->refused_at ? 'Refused, as the gold fell short' : ($delivery->delivered_at ?? 'Waiting') }}</td>
                </tr>
            @empty
                <tr>
                    <td colspan="5">What you buy shows here.</td>
                </tr>
            @endforelse
        </tbody>
    </table>
</x-layout>
