# Website

The page at <https://nojcc.github.io/chain-yanker/>. Its own text is in [`src/content.ts`](src/content.ts). The milestones come from Linear when the site is built, so their wording is changed there.

## Run it

It needs the Node version in [`.nvmrc`](.nvmrc).

```sh
npm ci
npm run dev:sample
```

`dev:sample` and `build:sample` use made-up milestones. `dev` and `build` read the real ones, with a Linear API key in `.env.local`:

```sh
cp .env.example .env.local
```

The key needs only the Read permission. Git ignores `.env.local`.

## Check it

```sh
npx playwright install chromium firefox webkit
npm run check
```

This checks the format, types, lint and unused code, and runs the unit tests and the browser tests. One of them compares the logo with [`spec/specimen.html`](spec/specimen.html), pixel for pixel. It saves both side by side in `test-results/`.

`npm run images` makes the icons and the social image again. That's needed only when the logo changes.

## Publish it

The [workflow](../.github/workflows/website.yml) publishes the site when a change to it reaches `main`, once a day, and by hand:

```sh
gh workflow run website.yml
```

If Linear doesn't answer as expected, or a check fails, the published site stays as it was.

## License

The code is under the repository's [MIT license](../LICENSE). The Chain Yanker font isn't: [all rights reserved](src/fonts/LICENSE).
